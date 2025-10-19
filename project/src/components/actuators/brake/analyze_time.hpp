#include <map>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <cstdint>
#include <cstring>

constexpr long long TARGET_PERIOD_US = 90'000;
constexpr long long DELAY_US         = 3'000;
constexpr long long TOLERANCE_US     = 10'000;

struct MacAddress {
    uint8_t bytes[6];

    // Comparison operator for std::map
    bool operator<(const MacAddress& other) const {
        return std::memcmp(bytes, other.bytes, 6) < 0;
    }
};

struct MacStats {
    long long last_timestamp = 0;
    int correct = 0;
    int incorrect = 0;
};

void analyze_packet_timing(const uint8_t mac[6], long long timestamp) {
    static std::map<MacAddress, MacStats> mac_stats;
    static int total_packets = 0;

    MacAddress mac_addr;
    std::memcpy(mac_addr.bytes, mac, 6);

    auto& stats = mac_stats[mac_addr];
    if (stats.last_timestamp != 0) {
        long long interval = timestamp - stats.last_timestamp;
        if (std::abs(interval - TARGET_PERIOD_US - DELAY_US) <= TOLERANCE_US) {
            stats.correct++;
        } else {
            stats.incorrect++;
        }
    }
    stats.last_timestamp = timestamp;
    total_packets++;

    if (total_packets % 100 == 0) {
        std::cout << "Packet Timing Statistics (per MAC):" << std::endl;
        for (const auto& entry : mac_stats) {
            const MacAddress& mac_addr = entry.first;
            const MacStats& stats = entry.second;
            std::cout << "MAC: ";

            for (int i = 0; i < 6; ++i) {
                std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)mac_addr.bytes[i];
                if (i < 5) std::cout << ":";
            }
            std::cout << std::dec;

            std::cout << " Correct: " << stats.correct << ", Incorrect: " << stats.incorrect << std::endl;
        }
    }
}
