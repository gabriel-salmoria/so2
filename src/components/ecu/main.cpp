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
#include "../../include/api/ethernet.hpp" // Should contain the definition for NIC template and Ethernet::Address
#include "../../include/api/nic.hpp"      // Your concrete NIC implementation (e.g., using RawSocketEngine)
#include "../../include/api/socket_engine.hpp"

// Function for the receiver thread lopp
void receiver_thread_func(NIC* nic) {
    std::cout << "[Receiver] Receiver thread started." << std::endl;

    // Prepare variables to hold information about the incoming packet
    Ethernet::Address source_addr;
    Ethernet::Protocol proto;
    
    // Use a buffer to store the raw data of the received packet.
    // The size should be large enough for a standard Ethernet frame payload.
    std::vector<unsigned char> receive_buffer(1518);

    while (true) {
        // This is a blocking call. The thread will sleep here until a packet arrives.
        int bytes_received = nic->receive(source_addr, proto, receive_buffer.data(), receive_buffer.size());

        if (bytes_received > 0) {
            // For this test, we assume the data is a single integer.
            // We must check the size to avoid reading out of bounds.
            if (bytes_received >= sizeof(int)) {
                int received_value;
                memcpy(&received_value, receive_buffer.data(), sizeof(int));

                // Print the details of the received packet
                std::cout << "[Receiver] <<< Received " << bytes_received << " bytes"
                          // << " from " << source_addr.to_string() // Assumes Address has a to_string() method
                          << " | Protocol: " << std::hex << proto
                          << " | Data: " << std::dec << received_value << std::endl;
            }
        }
    }
}


int main() {
    std::cout << "[Main] ECU application starting..." << std::endl;

    try {
        // Initialize the Network Interface
        SocketEngine eng;
        NIC nic(&eng);
        // std::cout << "[Main] NIC initialized. My MAC address is: " << nic::Address << std::endl;

        // Start the Receiver Thread (send it nic address for it to use)
        std::thread receiver(receiver_thread_func, &nic);

        // Prepare for generating random data and sleep times.
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> value_dist(40, 70); // Random speed: 40-70 m/s
        std::uniform_int_distribution<> sleep_dist(2000, 5000); // Random sleep: 2.0-5.0 seconds

        // All ECUs will use this same protocol number to communicate and always broadcast.
        const Ethernet::Protocol ECU_PROTOCOL = 0x88B5; // Example protocol for vehicle comms

        std::cout << "[Main] Starting main sender loop..." << std::endl;

        // 4. --- Main Sender Loop ---
        while (true) {
            // Generate some random data to simulate a sensor reading.
            int vehicle_speed = value_dist(gen);

            // Use the simple NIC::send method to broadcast the data.
            // The NIC will handle allocating a buffer, creating the Ethernet frame,
            // and sending it.
            int bytes_sent = nic.send(Ethernet::BROADCAST, ECU_PROTOCOL, &vehicle_speed, sizeof(vehicle_speed));

            if (bytes_sent > 0) {
                std::cout << "[Sender] >>> Sent " << bytes_sent << " bytes"
                          << " | Data: " << vehicle_speed << std::endl;
            } else {
                std::cerr << "[Sender] Failed to send packet." << std::endl;
            }

            // Sleep for a random duration to simulate a variable rate of sensor readings.
            int sleep_ms = sleep_dist(gen);
            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
        }

        // The code will not reach here in this infinite loop, but it's good practice.
        // In a real application, you'd have a shutdown signal to break the loops.
        receiver.join();

    } catch (const std::exception& e) {
        std::cerr << "[Main] A critical error occurred: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
