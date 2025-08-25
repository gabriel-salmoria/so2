/**
 * @file ecu.cpp
 * @brief A dummy ECU test application for the autonomous vehicle communication API.
 *
 * This program simulates a single vehicle's ECU. It performs two main tasks concurrently:
 * 1. Main Thread (Sender): Periodically generates random data (like vehicle speed)
 * and broadcasts it over the network using the NIC.
 * 2. Receiver Thread (Listener): Continuously listens for incoming packets from
 * other ECUs and prints their contents to the console.
 *
 * This setup allows you to run the same executable on multiple QEMU VMs to test
 * that they can successfully send and receive raw Ethernet frames between each other.
 */

#include <iostream>
#include <thread>         // For std::thread
#include <chrono>         // For std::chrono::milliseconds
#include <random>         // For random number generation
#include <vector>         // For data buffers
#include <cstring>        // For memcpy

// --- API Headers ---
#include "api/ethernet.hpp" // Should contain the definition for NIC template and Ethernet::Address
#include "api/nic.hpp"      // Your concrete NIC implementation (e.g., using RawSocketEngine)
#include "api/engine.hpp"



// --- Receiver Thread ---
void receiver_thread_func(NIC* nic) {
    std::cout << "[Receiver] Receiver thread started." << std::endl;

    Ethernet::Address source_addr;
    Ethernet::Protocol proto;
    std::vector<unsigned char> receive_buffer(1518);

    std::string my_mac;
    for (int i = 0; i < 6; i++) {
        char buf[3];
        sprintf(buf, "%02x", nic->address().bytes[i]);
        my_mac += buf;
        if (i != 5) my_mac += ":";
    }

    while (true) {
        int bytes_received = nic->receive(source_addr, proto, receive_buffer.data(), receive_buffer.size());

        if (bytes_received > 0 && bytes_received >= (int)(6 + 1 + sizeof(int))) {
            std::string sender_mac;
            for (int i = 0; i < 6; i++) {
                char buf[3];
                sprintf(buf, "%02x", receive_buffer[i]);
                sender_mac += buf;
                if (i != 5) sender_mac += ":";
            }

            uint8_t new_flag = receive_buffer[6];
            int received_value;
            memcpy(&received_value, receive_buffer.data() + 7, sizeof(int));

            // don't log or return self received packets
            if (sender_mac == my_mac)
                continue;

            std::cout << "[Receiver] <<< Received " << bytes_received << " bytes"
                      << " | Protocol: " << std::hex << proto
                      << " | Data: " << std::dec << received_value
                      << " | From MAC: " << sender_mac
                      << " | New: " << (int)new_flag
                      << std::endl;


            // don't retransmit packets that are old.
            if (new_flag == 0)
                continue;

            // Send back with new_flag = 0
            std::vector<unsigned char> reply_buffer(6 + 1 + sizeof(int));
            for (int i = 0; i < 6; i++)
                reply_buffer[i] = nic->address().bytes[i];
            reply_buffer[6] = 0;
            memcpy(reply_buffer.data() + 7, &received_value, sizeof(int));

            nic->send(Ethernet::BROADCAST, proto, reply_buffer.data(), reply_buffer.size());
        }
    }
}

// --- Main ---
int main() {
    std::cout << "[Main] ECU application starting..." << std::endl;

    try {
        Engine eng;
        NIC nic(&eng);

        std::thread receiver(receiver_thread_func, &nic);

        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> value_dist(01, 10'000);       // Random speed
        std::uniform_int_distribution<> sleep_dist(2000, 5000);   // Random sleep: 2-5s

        const Ethernet::Protocol ECU_PROTOCOL = 0x88B5;

        std::cout << "[Main] Starting main sender loop..." << std::endl;

        while (true) {
            int vehicle_speed = value_dist(gen);

            std::vector<unsigned char> send_buffer(6 + 1 + sizeof(int));
            for (int i = 0; i < 6; i++)
                send_buffer[i] = nic.address().bytes[i];

            send_buffer[6] = 1; // new packet
            memcpy(send_buffer.data() + 7, &vehicle_speed, sizeof(int));

            int bytes_sent = nic.send(Ethernet::BROADCAST, ECU_PROTOCOL, send_buffer.data(), send_buffer.size());

            if (bytes_sent > 0) {
                std::cout << "[Sender] >>> Sent " << bytes_sent << " bytes"
                          << " | Data: " << vehicle_speed
                          << " | New: 1"
                          << std::endl;
            } else {
                std::cerr << "[Sender] Failed to send packet." << std::endl;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_dist(gen)));
        }


        receiver.join();

    } catch (const std::exception& e) {
        std::cerr << "[Main] A critical error occurred: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
