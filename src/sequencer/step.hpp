#pragma once
#include <string>
#include <functional>
#include <optional>
#include <variant>

/*
 * step.hpp
 * --------
 * Defines what a "step" is in our sequencer.
 *
 * In NI TestStand, every step has:
 *   - A name          (shown in the report)
 *   - A type          (Action, NumericLimit, PassFail)
 *   - A code module   (the function to call)
 *   - Optional limits (for NumericLimit steps)
 *   - A result        (filled in after execution)
 *
 * We model exactly that here.
 */

// ── Step types ────────────────────────────────────────────────────────────────
// These mirror the built-in step types in NI TestStand.
enum class StepType {
    Action,        // Executes code, no pass/fail evaluation
                   // TestStand equivalent: "Action" step

    NumericLimit,  // Executes code, compares returned double against [min, max]
                   // TestStand equivalent: "Numeric Limit Test" step

    PassFail       // Executes code, expects a boolean result
                   // TestStand equivalent: "Pass/Fail Test" step
};

// ── Step result ───────────────────────────────────────────────────────────────
enum class StepStatus {
    NotRun,
    Passed,
    Failed,
    Error       // Exception or unexpected return value
};

struct StepResult {
    StepStatus  status   = StepStatus::NotRun;
    std::string message;            // human-readable description
    double      numeric_value = 0;  // filled for NumericLimit steps
    double      duration_ms   = 0;  // execution time
};

// ── Numeric limits ────────────────────────────────────────────────────────────
// For NumericLimit steps: the acceptable range [low, high].
struct NumericLimits {
    double low;
    double high;
    std::string units;  // e.g. "V", "dBm", "ms" — for the report
};

// ── Step definition ───────────────────────────────────────────────────────────
// A step knows its type, its limits (if any), and holds the result after run.
// The actual function to call is assigned by the sequencer at runtime —
// this mirrors how TestStand links a step to its Code Module.
struct Step {
    std::string name;
    StepType    type;

    // Only populated for NumericLimit steps
    std::optional<NumericLimits> limits;

    // Result filled in by the sequencer after execution
    StepResult result;

    // ── Factory helpers ───────────────────────────────────────────────────────
    // Clean way to construct each step type without touching the struct directly.

    static Step make_action(const std::string& name) {
        return Step{name, StepType::Action, std::nullopt, {}};
    }

    static Step make_numeric_limit(const std::string& name,
                                   double low, double high,
                                   const std::string& units = "") {
        return Step{name, StepType::NumericLimit,
                    NumericLimits{low, high, units}, {}};
    }

    static Step make_pass_fail(const std::string& name) {
        return Step{name, StepType::PassFail, std::nullopt, {}};
    }
};