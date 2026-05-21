#pragma once
#include "step.hpp"
#include <vector>
#include <string>
#include <functional>
#include <unordered_map>

/*
 * sequencer.hpp
 * -------------
 * The Sequencer is the "engine" — it runs the steps in order,
 * calls the right function for each step, evaluates the result,
 * and decides whether to continue or stop on failure.
 *
 * In NI TestStand this is called the "Process Model".
 * It controls the flow: what happens when a step passes, fails,
 * or throws an error.
 *
 * Key design decision: the Sequencer does NOT know what functions
 * exist. Instead, you register functions by name before running.
 * This mirrors how TestStand links steps to Code Modules at runtime.
 *
 * Usage:
 *   Sequencer seq("My Sequence");
 *
 *   // Register your code modules (the functions TestStand would call)
 *   seq.register_action("setup",   []() { ... });
 *   seq.register_numeric("measure_voltage", []() { return 3.31; });
 *   seq.register_passfail("check_comms",    []() { return true; });
 *
 *   // Define the sequence (load from JSON or add manually)
 *   seq.add_step(Step::make_action("setup"));
 *   seq.add_step(Step::make_numeric_limit("measure_voltage", 3.2, 3.4, "V"));
 *   seq.add_step(Step::make_pass_fail("check_comms"));
 *
 *   // Run
 *   seq.run();
 */

// Function signatures for each step type
// These are what your "code module" functions look like
using ActionFn       = std::function<void()>;
using NumericFn      = std::function<double()>;
using PassFailFn     = std::function<bool()>;

class Sequencer {
public:

    // stop_on_fail: if true, sequence stops at first failure (like TestStand's
    // "Stop on Failure" option). If false, runs all steps regardless.
    explicit Sequencer(const std::string& name, bool stop_on_fail = true);

    // ── Register code modules ─────────────────────────────────────────────────
    // Call these before run() to bind step names to functions.
    void register_action  (const std::string& name, ActionFn   fn);
    void register_numeric (const std::string& name, NumericFn  fn);
    void register_passfail(const std::string& name, PassFailFn fn);

    // ── Build the sequence ────────────────────────────────────────────────────
    void add_step(Step step);

    // Load sequence definition from a JSON file.
    // The JSON defines step names and types; functions must be registered
    // separately (same separation as TestStand .seq + Code Module DLL).
    void load_from_json(const std::string& filepath);

    // ── Execute ───────────────────────────────────────────────────────────────
    // Runs all steps in order. Fills in step.result for each step.
    // Returns true if all steps passed, false otherwise.
    bool run();

    // ── Access results ────────────────────────────────────────────────────────
    const std::vector<Step>& steps()    const { return steps_; }
    const std::string&       name()     const { return name_;  }
    bool                     passed()   const { return overall_pass_; }

private:
    std::string        name_;
    bool               stop_on_fail_;
    std::vector<Step>  steps_;
    bool               overall_pass_ = true;

    // Registered code modules
    std::unordered_map<std::string, ActionFn>   action_fns_;
    std::unordered_map<std::string, NumericFn>  numeric_fns_;
    std::unordered_map<std::string, PassFailFn> passfail_fns_;

    // Execute a single step and fill in its result
    void run_step(Step& step);
};