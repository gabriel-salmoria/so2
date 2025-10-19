#include "Brake.hpp"
#include "helpers/packets.hpp"
#include "analyze_time.hpp"

#include <iostream>
#include <chrono>
#include <iomanip>


Brake::Brake(Communicator<RT_CSVP>* comm)
    : Actuator<RT_CSVP>(comm, 0.0f, 100.0f), _running(false) {} // Limites de 0 a 100%

Brake::~Brake() {
    if (_running) shutdown();
}

void Brake::initialize() {
    _running = true;
    this->_communicator->subscribe(COMMAND_SUBSCRIBE, SPEED_INFO);


    std::cout << "[" << _port << "] Brake: Aguardando 1 segundo para o sistema estabilizar..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(1));

    std::cout << "[" << _port << "] Brake: Enviando mensagem de INTERESSE por velocidade." << std::endl;
    MessagePacket interest_packet;

    // send to other VMS
    for (int i = 0; i < 6; i++) {
        interest_packet.sender_mac[i] = 0;
        interest_packet.receiver_mac[i] = 0xff;
    }
    interest_packet.sender_port = _port;
    interest_packet.receiver_port = 1;
    interest_packet.data_type = SPEED_INTEREST;
    interest_packet.data.f = PERIOD_VMS_US;

    this->_communicator->send(&interest_packet, sizeof(interest_packet));


    // send to SHM
    for (int i = 0; i < 6; i++) {
        interest_packet.sender_mac[i] = 0;
        interest_packet.receiver_mac[i] = 0;
    }
    interest_packet.sender_port = _port;
    interest_packet.receiver_port = 0;
    interest_packet.data_type = SPEED_INTEREST;
    interest_packet.data.f = PERIOD_SHM_US;


    this->_communicator->send(&interest_packet, sizeof(interest_packet));

    _process_thread = std::thread(&Brake::process, this);
    _receiver_thread = std::thread(&Brake::handleMessage, this, Message()); // Inicia a thread de recebimento
}

void Brake::shutdown() {
    _running = false;
    if (_process_thread.joinable()) _process_thread.join();
    if (_receiver_thread.joinable()) _receiver_thread.join();
}

void Brake::process() {
    while (_running) {
        // Simula o atuador ajustando seu estado para o alvo
        if (current_state > target_state) current_state -= 0.5f;

        std::cout << "[" << (int)_port << "] Brake: Estado Atual=" << current_state
                  << "%, Alvo=" << target_state << "%" << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(3'000));
    }
}

void Brake::handleMessage(const Message& msg_placeholder) {
    while(_running) {
        Message received_msg;
        received_msg.resize(sizeof(MessagePacket));

        // If no message was returned, skip to next iteration.
        if (!this->_communicator->receive(&received_msg)){
            continue;
        };

        long long timestamp = now_us();

        auto* packet = reinterpret_cast<MessagePacket*>(received_msg.data());

        long long period;
        if (packet->sender_mac[0] and packet->sender_mac[1]) period = PERIOD_VMS_US;
        else period = PERIOD_SHM_US;

        analyze_packet_timing(packet->sender_mac, timestamp, period);

        if (packet->data.f > 99) {
            std::cout << "[" << (int)_port << "] Brake: Novo alvo recebido: " << packet->data.f << "% Timestamp: " << timestamp << "\n";
        }



        setTarget(packet->data.f);
    }
}
