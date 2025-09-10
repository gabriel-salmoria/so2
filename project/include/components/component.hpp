#pragma once

#include <string>
#include <iostream> // Incluído para std::cout
#include "api/communicator.hpp"
#include "api/message.hpp"

template<typename Protocol>
class Component {
public:
    
    Component(int component_id, const std::string& component_type, Communicator<Protocol>* comm)
        : _id(component_id),       
          _type(component_type),     
          _communicator(comm),
          _active(false) {}

    virtual ~Component() = default;

    // --- Métodos do Contrato (a serem implementados pelas classes filhas) 
    virtual void initialize() = 0;
    virtual void process() = 0; 
    virtual void shutdown() = 0;
    virtual void handleMessage(const Message& msg) = 0; // Lógica para reagir a mensagens

    // --- Métodos de Controle do Ciclo de Vida (concretos) 
    virtual void start() {
        _active = true;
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
    int getId() const { return _id; } 
    std::string getType() const { return _type; }

protected: 
    int _id;
    std::string _type;
    Communicator<Protocol>* _communicator;
    bool _active;
    bool isGateway = false;
};