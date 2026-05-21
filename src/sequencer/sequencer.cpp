#include "sequencer.hpp"
#include <stdexcept>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>

/*
 * sequencer.cpp
 * -------------
 * Implementation of the Sequencer engine.
 *
 * The core logic is in run_step(): given a step, find the registered
 * function for it, call it, measure the time, evaluate the result
 * against the limits, and set the step status.
 *
 * This is exactly what NI TestStand does internally for every step
 * execution — we just make it visible and explicit.
 */

// ── Minimal JSON parser ───────────────────────────────────────────────────────
// We parse the sequence JSON manually to avoid external dependencies.
// The JSON format is simple enough that we don't need a full parser.
// In production you would use nlohmann/json or similar.

static std::string json_get_string(const std::string& json,
                                   const std::string& key)
{
    // Finds: "key": "value" and returns value
    std::string search = "\"" + key + "\"";
    auto pos = json.find(search);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos);
    if (pos == std::string::npos) return "";
    pos = json.find('"', pos);
    if (pos == std::string::npos) return "";
    auto end = json.find('"', pos + 1);
    if (end == std::string::npos) return "";
    return json.substr(pos + 1, end - pos - 1);
}

static double json_get_double(const std::string& json,
                               const std::string& key,
                               double default_val = 0.0)
{
    std::string search = "\"" + key + "\"";
    auto pos = json.find(search);
    if (pos == std::string::npos) return default_val;
    pos = json.find(':', pos);
    if (pos == std::string::npos) return default_val;
    // skip whitespace
    ++pos;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) ++pos;
    try { return std::stod(json.substr(pos)); }
    catch (...) { return default_val; }
}

// ── Constructor ───────────────────────────────────────────────────────────────

Sequencer::Sequencer(const std::string& name, bool stop_on_fail)
    : name_(name), stop_on_fail_(stop_on_fail) {}

// ── Register code modules ─────────────────────────────────────────────────────

void Sequencer::register_action(const std::string& name, ActionFn fn) {
    action_fns_[name] = std::move(fn);
}

void Sequencer::register_numeric(const std::string& name, NumericFn fn) {
    numeric_fns_[name] = std::move(fn);
}

void Sequencer::register_passfail(const std::string& name, PassFailFn fn) {
    passfail_fns_[name] = std::move(fn);
}

// ── Build sequence ────────────────────────────────────────────────────────────

void Sequencer::add_step(Step step) {
    steps_.push_back(std::move(step));
}

void Sequencer::load_from_json(const std::string& filepath) {
    // Read file
    std::ifstream f(filepath);
    if (!f.is_open())
        throw std::runtime_error("Cannot open sequence file: " + filepath);

    std::string content((std::istreambuf_iterator<char>(f)),
                         std::istreambuf_iterator<char>());

    // Find the "steps" array: [...] and parse each {...} block
    auto arr_start = content.find('[');
    auto arr_end   = content.rfind(']');
    if (arr_start == std::string::npos || arr_end == std::string::npos)
        throw std::runtime_error("Invalid JSON: no steps array found");

    std::string arr = content.substr(arr_start + 1, arr_end - arr_start - 1);

    // Split into individual step objects by finding matching braces
    size_t pos = 0;
    while (pos < arr.size()) {
        auto obj_start = arr.find('{', pos);
        if (obj_start == std::string::npos) break;

        // Find matching closing brace
        int depth = 1;
        size_t obj_end = obj_start + 1;
        while (obj_end < arr.size() && depth > 0) {
            if (arr[obj_end] == '{') ++depth;
            if (arr[obj_end] == '}') --depth;
            ++obj_end;
        }
        std::string obj = arr.substr(obj_start, obj_end - obj_start);

        std::string step_name = json_get_string(obj, "name");
        std::string step_type = json_get_string(obj, "type");

        if (step_type == "Action") {
            add_step(Step::make_action(step_name));
        } else if (step_type == "NumericLimit") {
            double low    = json_get_double(obj, "low");
            double high   = json_get_double(obj, "high");
            std::string u = json_get_string(obj, "units");
            add_step(Step::make_numeric_limit(step_name, low, high, u));
        } else if (step_type == "PassFail") {
            add_step(Step::make_pass_fail(step_name));
        }

        pos = obj_end;
    }
}

// ── Run ───────────────────────────────────────────────────────────────────────

bool Sequencer::run() {
    overall_pass_ = true;
    printf("\n  Running sequence: %s\n", name_.c_str());
    printf("  %-30s %-14s %-12s %s\n", "Step", "Type", "Value", "Result");
    printf("  %s\n", std::string(70, '-').c_str());

    for (auto& step : steps_) {
        run_step(step);

        // Print one line per step (like TestStand's execution panel)
        const char* status =
            step.result.status == StepStatus::Passed  ? "PASS"  :
            step.result.status == StepStatus::Failed  ? "FAIL"  :
            step.result.status == StepStatus::Error   ? "ERROR" : "?";

        if (step.type == StepType::NumericLimit) {
            printf("  %-30s %-14s %-12.4f %s\n",
                   step.name.c_str(), "NumericLimit",
                   step.result.numeric_value, status);
        } else {
            printf("  %-30s %-14s %-12s %s\n",
                   step.name.c_str(),
                   step.type == StepType::Action ? "Action" : "PassFail",
                   step.result.message.c_str(), status);
        }

        if (step.result.status != StepStatus::Passed) {
            overall_pass_ = false;
            if (stop_on_fail_) {
                printf("  [stop_on_fail] Stopping sequence after failure.\n");
                break;
            }
        }
    }

    return overall_pass_;
}

// ── Run a single step ─────────────────────────────────────────────────────────

void Sequencer::run_step(Step& step) {
    auto t_start = std::chrono::high_resolution_clock::now();

    try {
        switch (step.type) {

        // ── Action step ───────────────────────────────────────────────────────
        // Just calls the function. No evaluation. Always passes if no exception.
        case StepType::Action: {
            auto it = action_fns_.find(step.name);
            if (it == action_fns_.end())
                throw std::runtime_error("No function registered for: " + step.name);
            it->second();   // call the code module
            step.result.status  = StepStatus::Passed;
            step.result.message = "OK";
            break;
        }

        // ── NumericLimit step ─────────────────────────────────────────────────
        // Calls function, gets a double, compares against [low, high].
        // This is the most common step type in RF and electronics test.
        case StepType::NumericLimit: {
            auto it = numeric_fns_.find(step.name);
            if (it == numeric_fns_.end())
                throw std::runtime_error("No function registered for: " + step.name);

            double value = it->second();   // call the code module
            step.result.numeric_value = value;

            if (step.limits) {
                bool in_range = (value >= step.limits->low &&
                                 value <= step.limits->high);
                step.result.status = in_range ? StepStatus::Passed
                                              : StepStatus::Failed;
                step.result.message = in_range ? "In range" : "Out of range";
            } else {
                // No limits defined → just record the value, always pass
                step.result.status  = StepStatus::Passed;
                step.result.message = "No limits";
            }
            break;
        }

        // ── PassFail step ─────────────────────────────────────────────────────
        // Calls function, expects a bool. True = PASS, False = FAIL.
        case StepType::PassFail: {
            auto it = passfail_fns_.find(step.name);
            if (it == passfail_fns_.end())
                throw std::runtime_error("No function registered for: " + step.name);

            bool ok = it->second();   // call the code module
            step.result.status  = ok ? StepStatus::Passed : StepStatus::Failed;
            step.result.message = ok ? "true" : "false";
            break;
        }
        }

    } catch (const std::exception& e) {
        // If the code module throws, mark step as Error.
        // TestStand does the same: unhandled exceptions become Error steps.
        step.result.status  = StepStatus::Error;
        step.result.message = e.what();
    }

    auto t_end = std::chrono::high_resolution_clock::now();
    step.result.duration_ms =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();
}