#include "Brake.hpp"
#include "helpers/analyze_time.hpp"

#include <iostream>
#include <chrono>
#include <iomanip>


Brake::Brake(Communicator<RT_CSVP>* comm)
    : Actuator<RT_CSVP>(comm, 0.0f, 100.0f), _running(false) {
        _subscriber = std::make_unique<DataEndpoint<float>>(
        _communicator,
        SPEED_INFO,
        SPEED_INTEREST
    );
    } // Limites de 0 a 100%

Brake::~Brake() {
    if (_running) shutdown();
}

void Brake::initialize() {
    _running = true;
    //this->_communicator->subscribe(COMMAND_SUBSCRIBE, SPEED_INFO);
    std::cout << "[" << _port << "] Brake: Iniciando subscrições..." << std::endl;
    _subscriber->start(DataEndpointRole::Consumer);
    _subscriber->subscribe(PERIOD_SHM_US, false); // Interesse na SHM (interno)
    _subscriber->subscribe(PERIOD_VMS_US, true);  // Interesse nas VMS (externo)


    std::cout << "[" << _port << "] Brake: Aguardando 1 segundo para o sistema estabilizar..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(1));


    _process_thread = std::thread(&Brake::process, this);
    _data_processing_thread = std::thread(&Brake::data_processing_loop, this); // Inicia a thread de recebimento
}

void Brake::shutdown() {
    _running = false;
    if (_process_thread.joinable()) _process_thread.join();
    if (_data_processing_thread.joinable()) _data_processing_thread.join();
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
    // não é mais utilizada pois o DataEndpoint gerencia as mensagens
}

/**
 * @brief Thread principal que processa os dados recebidos.
 * Bloqueia até que um novo dado chegue.
 */
void Brake::data_processing_loop() {
    while(_running) {
        
        // Bloqueia aqui até que o DataEndpoint receba um novo dado
        ReceivedData<float> data = _subscriber->get_data();

        // Se _running for false, o endpoint foi parado, saímos do loop
        if (!_running) break;

        long long period;
        if (data.sender_mac[0] != 0 || data.sender_mac[1] != 0)
             period = PERIOD_VMS_US;
        else period = PERIOD_SHM_US;

        analyze_packet_timing(data.sender_mac, data.timestamp_us, period);

        if (data.value > 99) { 
            std::cout << "[" << (int)_port << "] Brake: Novo alvo recebido: " << data.value << " Timestamp: " << data.timestamp_us << "\n";
        }
        
        setTarget(data.value);
    }
}