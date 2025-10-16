#include "SpeedSensor.hpp"
#include "helpers/packets.hpp"
#include <iostream>
#include <random>
#include <chrono>

SpeedSensor::SpeedSensor(Communicator<RT_CSVP>* comm)
    : Sensor<RT_CSVP>(comm, 0.1f), _running(false) {} // Taxa de amostragem de 1 Hz

SpeedSensor::~SpeedSensor() {
    if (_running) shutdown();
}

void SpeedSensor::initialize() {
    _running = true;
    calibrate();
    sem_init(&listener_semaphore, 0, 0);
    _process_thread = std::thread(&SpeedSensor::process, this);
    _interest_receiver = std::thread(&SpeedSensor::interestReceiver, this);
    _interest_sender = std::thread(&SpeedSensor::interestSender, this);
}

void SpeedSensor::shutdown() {
    _running = false;
    if (_process_thread.joinable()) _process_thread.join();
}

void SpeedSensor::process() {
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    while (_running) {
        float new_speed = read();
        long long timestamp = now_us();
        std::cout << "[" << _port << "] SpeedSensor leu: " << new_speed << " km/h."
        << " Timestamp: " << timestamp << std::endl;

        MessagePacket packet;

        for (int i = 0; i < 6; i++) {
            packet.sender_mac[i] = 0;
            packet.receiver_mac[i] = 0;
        }

        packet.sender_port = _port;
        packet.receiver_port = 0;

        packet.data_type = SPEED_INFO;
        packet.data.f = new_speed;


        _communicator->send(&packet, sizeof(packet));

        // Dorme pelo intervalo definido pelo sampling_rate
        long sleep_duration_ms = static_cast<long>(500.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_duration_ms));
    }
}

void SpeedSensor::interestReceiver() {
    _communicator->subscribe(COMMAND_SUBSCRIBE, SPEED_INTEREST);

    while (_running)  {
        Message received_msg;
        received_msg.resize(sizeof(MessagePacket));

        if (!_communicator->receive(&received_msg)) {
            continue;
        }

        auto* interest_packet = reinterpret_cast<MessagePacket*>(received_msg.data());

        requester_port = interest_packet->sender_port;
        memcpy(requester_mac, interest_packet->sender_mac, 6);

        period = interest_packet->data.f;

        std::cout << "[" << (int)_port << "] SpeedSensor: Recebeu INTERESSE da porta " << (int)requester_port
                  << ". Período: " << period << "us. Iniciando resposta UNICAST." << std::endl;

        sem_post(&listener_semaphore);
    }
}

void SpeedSensor::interestSender(){

    sem_wait(&listener_semaphore);

    while (this->_running) {
        float current_speed = read();
        MessagePacket response_packet;

        for (int i = 0; i < 6; i++) {
            response_packet.sender_mac[i] = 0;
            response_packet.receiver_mac[i] = requester_mac[i];
        }

        response_packet.sender_port = this->_port;

        response_packet.data_type = SPEED_INFO;
        response_packet.data.f = current_speed;

        this->_communicator->send(&response_packet, sizeof(response_packet));
        long long timestamp = now_us();

        std::cout << "[" << _port << "] SpeedSensor: Mensagem de Resposta enviada! " << current_speed << " km/h."
        << " Timestamp: " << timestamp << std::endl;

        std::this_thread::sleep_for(std::chrono::microseconds(static_cast<long long>(period)));

    }
}

void SpeedSensor::handleMessage(const Message& msg) {
    // Sensores geralmente não processam mensagens recebidas
}


float SpeedSensor::read() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> distrib(50.0, 100.0);
    last_reading = distrib(gen);
    return last_reading;
}

bool SpeedSensor::calibrate() {
    std::cout << "[" << _port << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}
