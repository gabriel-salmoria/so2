#include <iostream>
#include <thread>
#include <chrono>
#include <random>
#include <vector>
#include <cstring>

// --- API Headers ---
#include "api/nic.hpp"
#include "api/rt_csvp.hpp"
#include "api/communicator.hpp"
#include "api/message.hpp"

// --- Estrutura do Pacote da Aplicação ---
// This struct defines the format of the data our application sends.
// It will be the content of the Message class.
struct AppPacket {
    Ethernet::Address sender_mac;
    uint8_t new_flag;
    int value;
} __attribute__((packed));


/**
 * @brief Function for the receiver thread.
 * Uses the Communicator to wait for messages and implements the retransmission logic.
 */
void receiver_thread_func(Communicator<RT_CSVP>* comm, const Ethernet::Address& my_mac) {
    std::cout << "[Receptor] Thread receptora iniciada na porta." << std::endl;

    while (true) {
        Message incoming_message;
        // Prepare the message to receive the largest possible packet.
        incoming_message.resize(sizeof(AppPacket));

        bool success = comm->receive(&incoming_message);

        if (success && incoming_message.size() == sizeof(AppPacket)) {
            // Convert the raw message data to our AppPacket struct.
            AppPacket* packet = reinterpret_cast<AppPacket*>(incoming_message.data());

            // Do not process packets sent by ourselves.
            if (packet->sender_mac == my_mac) {
                continue;
            }

            std::cout << "[Receptor] <<< Mensagem recebida de " << packet->sender_mac.to_string()
                      << " | Dados: " << packet->value
                      << " | New: " << (int)packet->new_flag
                      << std::endl;

            // Do not retransmit packets that are already "old".
            if (packet->new_flag == 0) {
                continue;
            }

            // Retransmit the packet, but with the "new" flag set to zero.
            AppPacket reply_packet;
            reply_packet.sender_mac = my_mac; // The sender is now us.
            reply_packet.new_flag = 0;        // Mark as an "old" packet.
            reply_packet.value = packet->value;

            Message reply_message(&reply_packet, sizeof(reply_packet));
            comm->send(&reply_message);
        }
    }
}


int main() {
    std::cout << "[Main] Aplicação da ECU iniciando..." << std::endl;

    try {
        // 1. --- Initialize the Communication Stack ---
        NIC nic;
        RT_CSVP channel(&nic);
        const RT_CSVP::Port ECU_PORT = 1001;
        
        // Create the full address for our communicator, using our MAC and port.
        RT_CSVP::Address my_address(nic.address(), ECU_PORT);
        Communicator<RT_CSVP> comm(&channel, my_address);

        std::cout << "[Main] Pilha de rede inicializada. Escutando no endereço: " 
                  << my_address.paddr().to_string() << ":" << my_address.port() << std::endl;

        // 2. --- Start the Receiver Thread ---
        // Pass the communicator and our own MAC address to the thread.
        std::thread receiver(receiver_thread_func, &comm, nic.address());

        // 3. --- Main Sending Loop ---
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> value_dist(1, 10000);
        std::uniform_int_distribution<> sleep_dist(2000, 5000);

        std::cout << "[Main] Iniciando loop de envio..." << std::endl;

        while (true) {
            // Prepare the application packet.
            AppPacket packet_to_send;
            packet_to_send.sender_mac = nic.address();
            packet_to_send.new_flag = 1; // Mark as a "new" packet.
            packet_to_send.value = value_dist(gen);

            // Place the packet inside a Message object.
            Message message_to_send(&packet_to_send, sizeof(packet_to_send));

            // Use the Communicator's clean interface to send the message.
            if (comm.send(&message_to_send)) {
                std::cout << "[Remetente] >>> Mensagem enviada. Dados: " << packet_to_send.value
                          << " | New: " << (int)packet_to_send.new_flag
                          << std::endl;
            } else {
                std::cerr << "[Remetente] Falha ao enviar mensagem." << std::endl;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_dist(gen)));
        }

        // This line will not be reached due to the infinite loop, but it's good practice
        // to show the intent to join the thread.
        receiver.join();

    } catch (const std::exception& e) {
        std::cerr << "[Main] Um erro crítico ocorreu: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}