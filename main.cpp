#include "src/sequencer/sequencer.hpp"
#include "src/sequencer/report.hpp"
#include "src/module/telemetry.hpp"

#include <cstdio>
#include <ctime>
#include <string>

int main() {
    printf("==============================================\n");
    printf("  Test Sequencer — Telemetry Verification\n");
    printf("==============================================\n");

    auto raw_packet = TelemetryParser::make_test_packet(42, 3.31, 24.5, -65.0, 0x01);

    TelemetryPacket packet;
    bool            packet_valid = false;

    Sequencer seq("Telemetry Packet Verification", /*stop_on_fail=*/false);
    seq.load_from_json("sequences/telemetry_test.json");

    seq.register_action("setup", [&]() {
        packet       = TelemetryParser::parse(raw_packet);
        packet_valid = true;
        printf("    Parsed packet #%d\n", packet.sequence_number);
    });

    seq.register_passfail("verify_checksum", [&]() {
        return TelemetryParser::verify_checksum(raw_packet);
    });

    seq.register_numeric("measure_voltage", [&]() -> double {
        if (!packet_valid) throw std::runtime_error("Packet not parsed");
        return packet.voltage_v;
    });

    seq.register_numeric("measure_temperature", [&]() -> double {
        if (!packet_valid) throw std::runtime_error("Packet not parsed");
        return packet.temperature_c;
    });

    seq.register_numeric("measure_rssi", [&]() -> double {
        if (!packet_valid) throw std::runtime_error("Packet not parsed");
        return packet.rssi_dbm;
    });

    seq.register_passfail("check_status_flags", [&]() {
        if (!packet_valid) return false;
        return (packet.status_flags & 0x01) != 0;
    });

    seq.register_action("cleanup", [&]() {
        packet_valid = false;
        printf("    Resources released.\n");
    });

    seq.run();

    Report::print_summary(seq.name(), seq.steps());

    char timestamp[32];
    time_t t = time(nullptr);
    strftime(timestamp, sizeof(timestamp), "%Y%m%d_%H%M%S", localtime(&t));
    std::string report_path = std::string("reports/report_") + timestamp + ".html";
    Report::save_html(seq.name(), seq.steps(), report_path);
    printf("  HTML report saved: %s\n\n", report_path.c_str());

    return seq.passed() ? 0 : 1;
}