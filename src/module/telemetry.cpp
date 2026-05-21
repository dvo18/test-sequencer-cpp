#include "telemetry.hpp"

/*
 * telemetry.cpp
 * -------------
 * Implementation of the telemetry packet parser.
 */

// ── Helpers ───────────────────────────────────────────────────────────────────

static uint16_t read_uint16_be(const std::vector<uint8_t>& buf, size_t offset) {
    return static_cast<uint16_t>((buf[offset] << 8) | buf[offset + 1]);
}

static int16_t read_int16_be(const std::vector<uint8_t>& buf, size_t offset) {
    return static_cast<int16_t>((buf[offset] << 8) | buf[offset + 1]);
}

// ── Parse ─────────────────────────────────────────────────────────────────────

TelemetryPacket TelemetryParser::parse(const std::vector<uint8_t>& raw) {
    if (raw.size() < 12)
        throw std::runtime_error("Packet too short: expected 12 bytes, got "
                                 + std::to_string(raw.size()));

    if (raw[0] != 0xAA)
        throw std::runtime_error("Invalid sync byte: expected 0xAA, got "
                                 + std::to_string(raw[0]));

    if (raw[1] != 0x01)
        throw std::runtime_error("Unknown packet ID: " + std::to_string(raw[1]));

    if (!verify_checksum(raw))
        throw std::runtime_error("Checksum mismatch");

    TelemetryPacket pkt;
    pkt.sequence_number = read_uint16_be(raw, 2);
    pkt.voltage_v       = read_uint16_be(raw, 4) / 1000.0;
    pkt.temperature_c   = read_int16_be (raw, 6) / 100.0;
    pkt.rssi_dbm        = read_int16_be (raw, 8) / 10.0;
    pkt.status_flags    = raw[10];

    return pkt;
}

// ── Checksum ──────────────────────────────────────────────────────────────────

bool TelemetryParser::verify_checksum(const std::vector<uint8_t>& raw) {
    if (raw.size() < 12) return false;
    uint8_t xor_val = 0;
    for (size_t i = 0; i < 11; ++i)
        xor_val ^= raw[i];
    return xor_val == raw[11];
}

// ── Build test packet ─────────────────────────────────────────────────────────

std::vector<uint8_t> TelemetryParser::make_test_packet(
    uint16_t seq,
    double   voltage_v,
    double   temperature_c,
    double   rssi_dbm,
    uint8_t  status_flags)
{
    std::vector<uint8_t> pkt(12, 0);

    pkt[0] = 0xAA;   // sync
    pkt[1] = 0x01;   // packet ID

    // Sequence number (big-endian)
    pkt[2] = (seq >> 8) & 0xFF;
    pkt[3] =  seq       & 0xFF;

    // Voltage: multiply by 1000, store as uint16
    uint16_t v_raw = static_cast<uint16_t>(voltage_v * 1000.0);
    pkt[4] = (v_raw >> 8) & 0xFF;
    pkt[5] =  v_raw       & 0xFF;

    // Temperature: multiply by 100, store as int16
    int16_t t_raw = static_cast<int16_t>(temperature_c * 100.0);
    pkt[6] = (static_cast<uint16_t>(t_raw) >> 8) & 0xFF;
    pkt[7] =  static_cast<uint16_t>(t_raw)        & 0xFF;

    // RSSI: multiply by 10, store as int16
    int16_t r_raw = static_cast<int16_t>(rssi_dbm * 10.0);
    pkt[8]  = (static_cast<uint16_t>(r_raw) >> 8) & 0xFF;
    pkt[9]  =  static_cast<uint16_t>(r_raw)        & 0xFF;

    pkt[10] = status_flags;

    // Checksum: XOR of bytes 0-10
    uint8_t xor_val = 0;
    for (size_t i = 0; i < 11; ++i) xor_val ^= pkt[i];
    pkt[11] = xor_val;

    return pkt;
}