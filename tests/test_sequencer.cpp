#include <gtest/gtest.h>
#include "src/sequencer/sequencer.hpp"
#include "src/module/telemetry.hpp"

TEST(TelemetryParser, ParsesValidPacket) {
    auto raw = TelemetryParser::make_test_packet(1, 3.31, 24.5, -65.0, 0x01);
    auto pkt = TelemetryParser::parse(raw);
    EXPECT_EQ(pkt.sequence_number, 1);
    EXPECT_NEAR(pkt.voltage_v,     3.31,  0.01);
    EXPECT_NEAR(pkt.temperature_c, 24.5,  0.1);
    EXPECT_NEAR(pkt.rssi_dbm,      -65.0, 0.1);
    EXPECT_EQ(pkt.status_flags, 0x01);
}

TEST(TelemetryParser, ValidChecksumPasses) {
    auto raw = TelemetryParser::make_test_packet(1, 3.3, 25.0, -70.0);
    EXPECT_TRUE(TelemetryParser::verify_checksum(raw));
}

TEST(TelemetryParser, CorruptedChecksumFails) {
    auto raw = TelemetryParser::make_test_packet(1, 3.3, 25.0, -70.0);
    raw[11] ^= 0xFF;
    EXPECT_FALSE(TelemetryParser::verify_checksum(raw));
}

TEST(TelemetryParser, ShortPacketThrows) {
    std::vector<uint8_t> short_pkt = {0xAA, 0x01, 0x00};
    EXPECT_THROW(TelemetryParser::parse(short_pkt), std::runtime_error);
}

TEST(TelemetryParser, NegativeTemperatureRoundtrip) {
    auto raw = TelemetryParser::make_test_packet(5, 3.3, -5.0, -80.0);
    auto pkt = TelemetryParser::parse(raw);
    EXPECT_NEAR(pkt.temperature_c, -5.0, 0.1);
}

TEST(Sequencer, AllStepsPassOnValidPacket) {
    auto raw = TelemetryParser::make_test_packet(1, 3.31, 24.5, -65.0, 0x01);
    TelemetryPacket pkt; bool valid = false;
    Sequencer seq("Test", false);
    seq.add_step(Step::make_action("setup"));
    seq.add_step(Step::make_pass_fail("verify_checksum"));
    seq.add_step(Step::make_numeric_limit("measure_voltage", 3.0, 3.6, "V"));
    seq.add_step(Step::make_pass_fail("check_status_flags"));
    seq.register_action("setup", [&]() { pkt = TelemetryParser::parse(raw); valid = true; });
    seq.register_passfail("verify_checksum", [&]() { return TelemetryParser::verify_checksum(raw); });
    seq.register_numeric("measure_voltage", [&]() -> double { return pkt.voltage_v; });
    seq.register_passfail("check_status_flags", [&]() { return (pkt.status_flags & 0x01) != 0; });
    EXPECT_TRUE(seq.run());
}

TEST(Sequencer, NumericLimitFailsWhenOutOfRange) {
    Sequencer seq("Test", false);
    seq.add_step(Step::make_numeric_limit("measure_voltage", 3.0, 3.6, "V"));
    seq.register_numeric("measure_voltage", []() -> double { return 4.5; });
    seq.run();
    EXPECT_EQ(seq.steps()[0].result.status, StepStatus::Failed);
}

TEST(Sequencer, StopOnFailHaltsSequence) {
    int calls = 0;
    Sequencer seq("Test", true);
    seq.add_step(Step::make_pass_fail("step1"));
    seq.add_step(Step::make_pass_fail("step2"));
    seq.register_passfail("step1", [&]() { ++calls; return false; });
    seq.register_passfail("step2", [&]() { ++calls; return true;  });
    seq.run();
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(seq.steps()[1].result.status, StepStatus::NotRun);
}

TEST(Sequencer, UnregisteredFunctionBecomesError) {
    Sequencer seq("Test", false);
    seq.add_step(Step::make_action("missing"));
    seq.run();
    EXPECT_EQ(seq.steps()[0].result.status, StepStatus::Error);
}

TEST(Sequencer, ExceptionBecomesErrorStep) {
    Sequencer seq("Test", false);
    seq.add_step(Step::make_numeric_limit("measure", 0.0, 10.0));
    seq.register_numeric("measure", []() -> double { throw std::runtime_error("hw fail"); return 0; });
    seq.run();
    EXPECT_EQ(seq.steps()[0].result.status, StepStatus::Error);
}

TEST(Sequencer, EmptySequencePasses) {
    Sequencer seq("Empty", false);
    EXPECT_TRUE(seq.run());
}