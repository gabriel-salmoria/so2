#pragma once

#include <string>
#include <memory>
#include <vector>
#include "api/communicator.hpp"
#include "api/message.hpp"

template<typename Protocol>
class Component {
protected:
    std::string id; // esse id pode ser o PID (se for, mudar de string para int), ou um nome como "sensor_temperatura_1"
    std::string type; // podemos remover, mas coloquei pra diferenciar, cado o id seja o PID (type seria sensor de rotação, sensor de temperatura)
    Communicator<Protocol>* communicator;
    bool active;

public:
    Component(const std::string& component_id, const std::string& component_type, 
              Communicator<Protocol>* comm)
        : id(component_id), type(component_type), communicator(comm), active(false) {}
    
    virtual ~Component() = default;

    // métodos abstratos que devem ser implementados pelas classes derivadas
    virtual void initialize() = 0;
    virtual void process() = 0;
    virtual void shutdown() = 0;
    
    // métodos concretos
    virtual void start() {
        active = true;
        initialize();
        std::cout << "[" << id << "] Componente iniciado" << std::endl;
    }
    
    virtual void stop() {
        active = false;
        shutdown();
        std::cout << "[" << id << "] Componente parado" << std::endl;
    }
    
    bool isActive() const { return active; }
    std::string getId() const { return id; }
    std::string getType() const { return type; }
    
    // método para processamento de mensagens recebidas
    virtual void handleMessage(const Message& msg) = 0;
};