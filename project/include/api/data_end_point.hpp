#pragma once

#include "api/communicator.hpp"
#include "helpers/packets.hpp"
#include "helpers/message.hpp"
#include "helpers/periodic_timer.hpp"

#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <vector>
#include <map>
#include <atomic>
#include <semaphore.h>
#include <memory>       
#include <cstring>     
#include <iostream>
#include <algorithm>   
#include <climits>
#include <optional>
enum class DataEndpointRole {
    Consumer,
    Producer, 
    Both      // Faz ambos (ex: um componente "fuser" ou "proxy")
};

template<typename T>
class DataEndpoint {
public:

    // construtor para interesse e resposta
    DataEndpoint(Communicator<RT_CSVP>* comm, DataType info_type, DataType interest_type)
        : _comm(comm), 
          _info_type(info_type), 
          _interest_type(interest_type), 
          _running(false),
          _has_first_interest(false) 
    {
        _my_port = comm->get_port();
        sem_init(&_interest_sem, 0, 0); // Inicia semáforo em 0
    }
    // construtor apenas para publicação direta
    DataEndpoint(Communicator<RT_CSVP>* comm, DataType info_type)
        : _comm(comm), 
          _info_type(info_type), 
          _interest_type(std::nullopt), // 
          _running(false),
          _has_first_interest(false) 
    {
        _my_port = comm->get_port();
        sem_init(&_interest_sem, 0, 0); 
    }

    ~DataEndpoint() {
        stop();
        sem_destroy(&_interest_sem);
    }


    void start(DataEndpointRole role = DataEndpointRole::Both) {
        _running = true;
        _role = role;
        // Thread única para receber todas as mensagens (Interesse e Dados)
        _message_dispatch_thread = std::thread(&DataEndpoint::message_dispatch_loop, this);
        // Thread para enviar respostas (se formos um publisher)
        _response_sender_thread = std::thread(&DataEndpoint::response_sender_loop, this);
    }

    // para todas as threads e limpa os recursos.
     
    void stop() {
        if (!_running) return;
        _running = false;
        
        _data_cv.notify_all(); // Acorda threads em get_data()
        sem_post(&_interest_sem); // Acorda a thread response_sender

        // Interrompe os timers para desbloquear os 'wait()'
        _response_timer.interrupt(); 
        for (auto& timer_ptr : _interest_timers) {
            timer_ptr->interrupt();
        }

        if (_message_dispatch_thread.joinable()) _message_dispatch_thread.join();
        if (_response_sender_thread.joinable()) _response_sender_thread.join();
        
        for(auto& th : _interest_sender_threads) {
            if (th.joinable()) th.join();
        }
        _interest_sender_threads.clear();
    }

    // --- API para Produtor (Publisher) ---

    /**
     * @brief (Publisher) Atualiza o valor do dado que este endpoint publica.
     * @param value novo valor a ser publicado.
     */
    void publish(T value) {
        std::lock_guard<std::mutex> lock(_value_mutex);
        _current_value = value;
    }

    // --- API para Consumidor (Subscriber) ---

    /**
     * @brief (Subscriber) Registra o interesse neste tipo de dado.
     * Inicia uma thread que enviará periodicamente a mensagem de interesse.
     * @param period_us O período de interesse (com que frequência queremos receber dados).
     * @param is_external True se o interesse for para outras VMs (via RawSocket),
     * False se for para a SHM local.
     */
    void subscribe(int period_us, bool is_external) {
    
        if (!_interest_type.has_value()) {
                std::cerr << "[DataEndpoint] ERRO: Tentativa de 'subscribe' num endpoint 'Publisher-Only'." << std::endl;
                return;
            }
        // Guarda o ponteiro do timer para podermos interrompê-lo no stop()
        std::unique_ptr<PeriodicTimer> timer = std::make_unique<PeriodicTimer>();
        _interest_timers.push_back(std::move(timer));

        _interest_sender_threads.push_back(
            std::thread(&DataEndpoint::interest_sender_loop, this, period_us, is_external, _interest_timers.back().get())
        );
    }

    /**
     * @brief (Subscriber) Método bloqueante para obter o próximo dado recebido.
     * @return Uma estrutura ReceivedData com o valor e metadados.
     */
    ReceivedData<T> get_data() {
        std::unique_lock<std::mutex> lock(_queue_mutex);
        _data_cv.wait(lock, [this]{ return !_data_queue.empty() || !_running; });
        
        if (!_running) return ReceivedData<T>{}; // Retorna vazio se foi parado

        ReceivedData<T> data = _data_queue.front();
        _data_queue.pop();
        return data;
    }
    /**
     * @brief (Publisher) Envia um valor imediatamente para componentes que não usam o sistema de interesse/resposta,
     * @param value O valor a ser enviado.
     * @param is_external True se for para outras VMs (RawSocket), False para SHM (padrão).
     */

    void publish_direct(T value, bool is_external = false) {
            MessagePacket packet;
            packet.sender_port = _my_port;
            packet.data_type = _info_type; // Usa o info_type do endpoint
            packet.timestamp = now_us();   // Carimba o tempo de envio

            // Coloca o valor no pacote
            if constexpr (std::is_same_v<T, float>) packet.data.f = value;
            else if constexpr (std::is_same_v<T, int>) packet.data.i = value;
            else static_assert(std::is_same_v<T, float> || std::is_same_v<T, int>, "Endpoint supports only float or int");

            if (is_external) {
                memcpy(packet.sender_mac, _comm->getAddress().paddr().bytes, 6);
                memset(packet.receiver_mac, 0xFF, 6); // Broadcast MAC
                packet.receiver_port = 1; // Gateway port
            } else {
                memset(packet.sender_mac, 0, 6); // MAC 00 para SHM
                memset(packet.receiver_mac, 0, 6);
                packet.receiver_port = 0; // Publish (via Gateway) na SHM
            }
            
            _comm->send(&packet, sizeof(packet));
        }
private:

    // Thread única que recebe todas as mensagens (Interesse e Dados)
    void message_dispatch_loop() {

        if (_role == DataEndpointRole::Consumer || _role == DataEndpointRole::Both) {
        _comm->subscribe(COMMAND_SUBSCRIBE, _info_type); // consumidor
        }


        if ((_role == DataEndpointRole::Producer || _role == DataEndpointRole::Both) && _interest_type.has_value()) {
        _comm->subscribe(COMMAND_SUBSCRIBE, _interest_type.value()); // produtor
        }

        Message msg;
        msg.resize(sizeof(MessagePacket));

        while (_running) {
            if (!_comm->receive(&msg)) continue; // Espera por uma mensagem
            //long long timestamp = now_us();
            auto* packet = reinterpret_cast<MessagePacket*>(msg.data());

            // 1. É uma mensagem de INTERESSE (alguém quer nosso dado)?
            if (_interest_type.has_value() && packet->data_type == _interest_type.value()) {
                handle_interest_message(packet);
            }
            // 2. É uma mensagem de DADOS (é um dado que nós queríamos)?
            else if (packet->data_type == _info_type) {
                handle_data_message(packet);
            }
        }
    }

    // (Publisher) Thread que envia os dados (respostas) periodicamente
    // para os componentes interessados.
    void response_sender_loop() {
            // Espera por um interessado ou comando de parada
            sem_wait(&_interest_sem);
            while (_running) {
                if (!_running) break;

                long long now = now_us(); // Pega o tempo de "agora" no início do loop
                T value;
                {
                    std::lock_guard<std::mutex> lock(_value_mutex);
                    value = _current_value;
                }

                MessagePacket packet;
                packet.sender_port = _comm->get_port();
                memcpy(packet.sender_mac, _comm->getAddress().paddr().bytes, 6);
                packet.data_type = _info_type;
                
                if constexpr (std::is_same_v<T, float>) packet.data.f = value;
                else if constexpr (std::is_same_v<T, int>) packet.data.i = value;
                else static_assert(std::is_same_v<T, float> || std::is_same_v<T, int>, "Endpoint supports only float or int");

                int min_time_us = INT_MAX; // Começa com valor máximo

                {
                    std::lock_guard<std::mutex> lock(_list_mutex);
                    
                    // Se não há interessados, espera um pouco e continua
                    if (_interested_list.empty()) {
                        min_time_us = 10000; // 10ms
                    } else {
                        // Processa todos os interessados que precisam receber mensagem
                        for (auto& interest : _interested_list) {
                            
                            // Verifica usando o 'now' do início do loop
                            if (interest.last_msg_time + interest.period <= now) {
                                memcpy(packet.receiver_mac, interest.requester_mac, 6);
                                packet.receiver_port = interest.requester_port;

                                // --- MUDANÇA 1: Define o timestamp ANTES de enviar ---
                                packet.timestamp = now_us(); // Pega o tempo exato do envio

                                _comm->send(&packet, sizeof(packet));
                                
                                std::cout << "[" << (int)_my_port << "] DataEndpoint >>> DADO ENVIADO para " 
                                          << (int)interest.requester_port
                                          // --- MUDANÇA (DEBUG): Imprime o timestamp enviado ---
                                          << " | Timestamp: " << packet.timestamp << std::endl;
                                
                                // --- MUDANÇA 2: Atualiza o last_msg_time com o timestamp REAL de envio ---
                                interest.last_msg_time = packet.timestamp;
                            }
                            
                            // Calcula o tempo até a próxima expiração (usando o 'now' do início do loop)
                            long long time_to_next = interest.last_msg_time + interest.period - now;
                            if (time_to_next > 0) {
                                min_time_us = std::min(min_time_us, static_cast<int>(time_to_next));
                            }
                        }
                        
                        // Se todos os tempos já expiraram (min_time_us ainda é INT_MAX), usa um valor padrão
                        if (min_time_us == INT_MAX) {
                            min_time_us = 1000; // 1ms
                        }
                    }
                }
                
                // Garante um tempo mínimo de espera
                min_time_us = std::max(1000, min_time_us); // Mínimo de 1ms
                
                _response_timer.start_oneshot(std::chrono::microseconds(min_time_us));
                if (_response_timer.wait() == 0) {
                    break; // Timer foi interrompido, sai do loop
                }
            }
        }
      

    /**
     * @brief (Subscriber) Thread que envia nossas mensagens de interesse periodicamente.
     */
    void interest_sender_loop(int period_us, bool is_external, PeriodicTimer* timer) {
        MessagePacket packet;
        packet.sender_port = _comm->get_port();
        packet.data_type = _interest_type.value(); 
        packet.data.f = static_cast<float>(period_us);

        if (is_external) {
            memcpy(packet.sender_mac, _comm->getAddress().paddr().bytes, 6);
            memset(packet.receiver_mac, 0xFF, 6); // Broadcast MAC
            packet.receiver_port = 1; // Gateway port
        } else {
            memset(packet.sender_mac, 0, 6); // MAC 00 para SHM
            memset(packet.receiver_mac, 0, 6);
            packet.receiver_port = 0; // Publish (via Gateway) na SHM
        }
        
        timer->start_periodic(std::chrono::microseconds(period_us));

        while(_running) {

            if (timer->wait() == 0) {
                break; // Timer foi interrompido, sai do loop
            }
            _comm->send(&packet, sizeof(packet));
    
        }
    }

    /**
     * @brief (Handler Interno) Processa uma mensagem de interesse recebida.
     */
    void handle_interest_message(MessagePacket* packet) {
        DataInterest req;
        req.requester_port = packet->sender_port;
        memcpy(req.requester_mac, packet->sender_mac, 6);
        req.period = (int)packet->data.f;
        req.last_msg_time = 0;

        bool already_listed = false;
        std::lock_guard<std::mutex> lock(_list_mutex);
        for (const auto& item : _interested_list) {
            if (item == req) {
                already_listed = true;
                break;
            }
        }

        if (!already_listed) {
            std::cout << "[Endpoint " << (int)_comm->get_port() << "] Novo interesse de " 
                      << (int)req.requester_port << " (MAC: " << (int)req.requester_mac[5] << ")" << std::endl;
            _interested_list.push_back(req);
            
            if (!_has_first_interest) {
                sem_post(&_interest_sem); // Libera a thread de envio
                _has_first_interest = true;
            }
        }
    }
    /**
     * @brief (Handler Interno) Processa uma mensagem de dados recebida.
     */
    void handle_data_message(MessagePacket* packet) {

        if(packet->sender_port == _my_port) {
            // Ignora dados enviados por nós mesmos
            return;
        }

        ReceivedData<T> data;
        if constexpr (std::is_same_v<T, float>) data.value = packet->data.f;
        else if constexpr (std::is_same_v<T, int>) data.value = packet->data.i;
        else static_assert(std::is_same_v<T, float> || std::is_same_v<T, int>, "Endpoint supports only float or int");
        
        memcpy(data.sender_mac, packet->sender_mac, 6);
        data.sender_port = packet->sender_port;
        data.timestamp_us = packet->timestamp;

        {
            std::lock_guard<std::mutex> lock(_queue_mutex);
            _data_queue.push(data);
        }
        _data_cv.notify_one(); // Acorda a thread em get_data()
    }

    // --- Membros Comuns ---
    Communicator<RT_CSVP>* _comm;
    DataType _info_type;
    std::optional<DataType> _interest_type;
    std::atomic<bool> _running;
    std::atomic<DataEndpointRole> _role;
    Port _my_port;

    // --- Threads ---
    std::thread _message_dispatch_thread;
    std::thread _response_sender_thread;
    std::vector<std::thread> _interest_sender_threads;

    // --- Estado de Publisher ---
    T _current_value;
    std::mutex _value_mutex;
    std::vector<DataInterest> _interested_list;
    std::mutex _list_mutex;
    sem_t _interest_sem;
    bool _has_first_interest;

    // --- Estado de Subscriber ---
    std::queue<ReceivedData<T>> _data_queue;
    std::mutex _queue_mutex;
    std::condition_variable _data_cv;

    // --- Timers ---
    PeriodicTimer _response_timer;
    std::vector<std::unique_ptr<PeriodicTimer>> _interest_timers;
};