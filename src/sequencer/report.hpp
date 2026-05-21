#pragma once
#include "step.hpp"
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <ctime>

/*
 * report.hpp
 * ----------
 * Generates a test report after the sequence finishes.
 *
 * In NI TestStand, reports are generated automatically at the end of
 * every sequence execution. They show each step, its result, the measured
 * value vs limits, and the overall PASS/FAIL.
 *
 * We generate a simple HTML report that looks professional and is easy
 * to open in any browser.
 */

class Report {
public:

    // ── Generate HTML report ──────────────────────────────────────────────────
    static void save_html(const std::string&       sequence_name,
                          const std::vector<Step>& steps,
                          const std::string&       filepath)
    {
        bool overall_pass = true;
        for (const auto& s : steps) {
            if (s.result.status == StepStatus::Failed ||
                s.result.status == StepStatus::Error) {
                overall_pass = false;
                break;
            }
        }

        std::ostringstream html;

        // ── HTML header ───────────────────────────────────────────────────────
        html << R"(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<title>Test Report — )" << sequence_name << R"(</title>
<style>
  body { font-family: monospace; background: #1e1e1e; color: #d4d4d4; padding: 2rem; }
  h1   { color: #569cd6; }
  h2   { color: #9cdcfe; margin-top: 2rem; }
  table { border-collapse: collapse; width: 100%; margin-top: 1rem; }
  th   { background: #2d2d2d; color: #569cd6; padding: .6rem 1rem; text-align: left; }
  td   { padding: .5rem 1rem; border-bottom: 1px solid #333; }
  tr:hover td { background: #2a2a2a; }
  .pass   { color: #4ec9b0; font-weight: bold; }
  .fail   { color: #f44747; font-weight: bold; }
  .error  { color: #ce9178; font-weight: bold; }
  .notrun { color: #808080; }
  .badge  { display:inline-block; padding:.3rem 1.2rem; border-radius:4px;
            font-size:1.4rem; font-weight:bold; margin-top:1rem; }
  .badge.pass { background:#1e3a2f; color:#4ec9b0; border:1px solid #4ec9b0; }
  .badge.fail { background:#3a1e1e; color:#f44747; border:1px solid #f44747; }
</style>
</head>
<body>
)";

        // ── Header ────────────────────────────────────────────────────────────
        html << "<h1>Test Report</h1>\n";
        html << "<p><strong>Sequence:</strong> " << sequence_name << "</p>\n";

        // Timestamp
        auto now = std::chrono::system_clock::now();
        auto t   = std::chrono::system_clock::to_time_t(now);
        html << "<p><strong>Date:</strong> " << std::ctime(&t) << "</p>\n";

        // Overall result badge
        html << "<div class=\"badge " << (overall_pass ? "pass" : "fail") << "\">"
             << (overall_pass ? "PASS" : "FAIL") << "</div>\n";

        // ── Steps table ───────────────────────────────────────────────────────
        html << "<h2>Step Results</h2>\n";
        html << R"(<table>
<tr>
  <th>#</th><th>Step Name</th><th>Type</th>
  <th>Value</th><th>Limits</th><th>Duration</th><th>Result</th>
</tr>
)";

        int i = 1;
        for (const auto& step : steps) {
            html << "<tr>";
            html << "<td>" << i++ << "</td>";
            html << "<td>" << step.name << "</td>";
            html << "<td>" << step_type_str(step.type) << "</td>";

            // Measured value
            if (step.type == StepType::NumericLimit) {
                html << "<td>" << std::fixed << std::setprecision(4)
                     << step.result.numeric_value;
                if (step.limits) html << " " << step.limits->units;
                html << "</td>";
            } else {
                html << "<td>" << step.result.message << "</td>";
            }

            // Limits
            if (step.limits) {
                html << "<td>[" << step.limits->low << ", "
                     << step.limits->high << "] " << step.limits->units << "</td>";
            } else {
                html << "<td>—</td>";
            }

            // Duration
            html << "<td>" << std::fixed << std::setprecision(2)
                 << step.result.duration_ms << " ms</td>";

            // Result
            std::string css = status_css(step.result.status);
            html << "<td class=\"" << css << "\">"
                 << status_str(step.result.status) << "</td>";

            html << "</tr>\n";
        }

        html << "</table>\n</body>\n</html>\n";

        // ── Write to file ─────────────────────────────────────────────────────
        std::ofstream f(filepath);
        f << html.str();
    }

    // ── Print summary to stdout ───────────────────────────────────────────────
    static void print_summary(const std::string&       sequence_name,
                               const std::vector<Step>& steps)
    {
        int passed = 0, failed = 0, errors = 0;
        for (const auto& s : steps) {
            switch (s.result.status) {
                case StepStatus::Passed: ++passed; break;
                case StepStatus::Failed: ++errors; break;  // intentional: counts as failed
                case StepStatus::Error:  ++errors; break;
                default: break;
            }
        }
        // Recalculate properly
        passed = 0; failed = 0; errors = 0;
        for (const auto& s : steps) {
            if (s.result.status == StepStatus::Passed)  ++passed;
            else if (s.result.status == StepStatus::Failed) ++failed;
            else if (s.result.status == StepStatus::Error)  ++errors;
        }

        bool overall = (failed == 0 && errors == 0);

        std::string sep(50, '=');
        printf("\n%s\n", sep.c_str());
        printf("  SEQUENCE : %s\n", sequence_name.c_str());
        printf("  TOTAL    : %d\n", (int)steps.size());
        printf("  PASSED   : %d\n", passed);
        printf("  FAILED   : %d\n", failed);
        printf("  ERRORS   : %d\n", errors);
        printf("  OVERALL  : %s\n", overall ? "PASS" : "FAIL");
        printf("%s\n\n", sep.c_str());
    }

private:

    static std::string step_type_str(StepType t) {
        switch (t) {
            case StepType::Action:       return "Action";
            case StepType::NumericLimit: return "NumericLimit";
            case StepType::PassFail:     return "PassFail";
        }
        return "Unknown";
    }

    static std::string status_str(StepStatus s) {
        switch (s) {
            case StepStatus::Passed:  return "PASS";
            case StepStatus::Failed:  return "FAIL";
            case StepStatus::Error:   return "ERROR";
            case StepStatus::NotRun:  return "NOT RUN";
        }
        return "?";
    }

    static std::string status_css(StepStatus s) {
        switch (s) {
            case StepStatus::Passed:  return "pass";
            case StepStatus::Failed:  return "fail";
            case StepStatus::Error:   return "error";
            case StepStatus::NotRun:  return "notrun";
        }
        return "";
    }
};