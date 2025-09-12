#pragma once

#include <string>
#include <iostream> // Incluído para std::cout

#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <unistd.h>
#include <semaphore.h>
#include <sys/wait.h>

#include "api/communicator.hpp"
#include "api/message.hpp"
#include "api/shm_layout.hpp"

template<typename Protocol>
class Component {
public:

    Component(int component_id, const std::string& component_type, Communicator<Protocol>* comm)
    : _id(component_id), _type(component_type), _communicator(comm), _active(false) {
        key_t key = ftok("shmfile", SHARED_MEMORY_KEY);
        int shmid = shmget(key, sizeof(SharedMemoryLayout), 0666 | IPC_CREAT);
        if (shmid < 0) {
            perror("shmget");
        }

        this->shm_layout = (SharedMemoryLayout*) shmat(shmid, nullptr, 0);
    }

    virtual ~Component() = default;

    // --- Métodos do Contrato (a serem implementados pelas classes filhas)
    virtual void initialize() = 0;
    virtual void process() = 0;
    virtual void shutdown() = 0;
    virtual void handleMessage(const Message& msg) = 0; // Lógica para reagir a mensagens

    // --- Métodos de Controle do Ciclo de Vida (concretos)
    virtual void start() {
        _active = true;

        if (!isGateway){
            Port port = this->shm_layout->sendRegistration();
            std::cout << "[" << _id << "] Componente " << " registrado no Gateway com a porta " << (int)port << "." << std::endl;
            this->_port = port;
        }

        initialize();
        std::cout << "[" << _id << "] Componente " << _type << " iniciado." << std::endl;
    }

    virtual void stop() {
        _active = false;
        shutdown();
        std::cout << "[" << _id << "] Componente " << _type << " parado." << std::endl;
    }

    // --- Getters ---
    bool isActive() const { return _active; }
    int getPort() const { return _port; }
    std::string getType() const { return _type; }

public:
    Port _port;
protected:
    int _id;
    std::string _type;
    Communicator<Protocol>* _communicator;
    bool _active;
    bool isGateway = false;
    SharedMemoryLayout* shm_layout;
};
