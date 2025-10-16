#include "TimeSensor.hpp"
#include "helpers/packets.hpp"
#include <iostream>
#include <random>
#include <chrono>

TimeSensor::TimeSensor(Communicator<RT_CSVP>* comm)
    : Sensor<RT_CSVP>(comm, 0.1f), _running(false) {
        this->_communicator->subscribe(COMMAND_SUBSCRIBE, RTT_INFO);
    }

TimeSensor::~TimeSensor() {
    if (_running) shutdown();
}

void TimeSensor::initialize() {
    _running = true;
    calibrate();
    _sender_thread = std::thread(&TimeSensor::RTTSender, this);
    _receiver_thread = std::thread(&TimeSensor::RTTReceiver, this);
}

void TimeSensor::shutdown() {
    _running = false;
    _sender_thread.join();
    _receiver_thread.join();
}

void TimeSensor::RTTSender() {

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> value_dist(1, 10000);
    std::uniform_int_distribution<> sleep_dist(2000, 3000);

    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    while (_running) {

        float current_value = read();
        long long now = now_us();


        MessagePacket packet;

        for (int i = 0; i < 6; i++) {
            packet.sender_mac[i] = 0;
            packet.receiver_mac[i] = 0xFF; //Antes era 0, pois no nosso protocolo não importava. 
                                           // Mas para conseguir broadcast agr precisa ser assim
        }

        packet.sender_port = _port;
        packet.receiver_port = 1;

        packet.data_type = RTT_INFO;
        packet.new_flag = 1;
        packet.data.i = current_value;


        std::cout << "[Remetente] >>> Mensagem enviada. Dados: " << packet.data.i
        << " Timestamp: " << now << std::endl;


        _communicator->send(&packet, sizeof(packet));

        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_dist(gen)));
    }
}

void TimeSensor::RTTReceiver() {
    while (_running) {
        Message received_msg;
        received_msg.resize(sizeof(MessagePacket));

        // If no message was returned, skip to next iteration.
        if (!this->_communicator->receive(&received_msg)){
            continue;
        };

        long long now = now_us();

        auto* packet = reinterpret_cast<MessagePacket*>(received_msg.data());

        if (packet->data.i != 0) {
            std::cout << "[Receptor] <<< Mensagem recebida | Dados: " << packet->data.i << " | New: " << (int)packet->new_flag
            << " Timestamp: " << now << std::endl;
        }


        if (packet->new_flag == 1) {
            MessagePacket reply_packet;

            for (int i = 0; i < 6; ++i) {
                reply_packet.sender_mac[i] = 0;
                reply_packet.receiver_mac[i] = 0xFF; 
            }

            reply_packet.sender_port = _port;
            reply_packet.receiver_port = 1;

            reply_packet.data_type = RTT_INFO;
            reply_packet.new_flag = 0;
            reply_packet.data.i = packet->data.i;

            this->_communicator->send(&reply_packet, sizeof(reply_packet));
        }
    }
}

void TimeSensor::handleMessage(const Message& msg) {
}

void TimeSensor::process(){

}


float TimeSensor::read() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> distrib(1, 1'000'000);
    last_reading = distrib(gen);
    return last_reading;
}

bool TimeSensor::calibrate() {
    std::cout << "[" << _port << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}
