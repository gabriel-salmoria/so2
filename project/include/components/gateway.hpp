#pragma once

#include "component.hpp"
#include <map>
#include <functional>
#include <vector>
#include <algorithm> // Necessário para std::remove
#include <iostream>

template<typename Protocol>
class Gateway : public Component<Protocol> {
public:
    // O construtor chama o da classe base Component
    Gateway(int gateway_id, Communicator<Protocol>* comm)
        : Component<Protocol>(gateway_id, "GATEWAY", comm) {}

    // Destrutor virtual padrão
    virtual ~Gateway() = default;

    // --- MÉTODOS CONCRETOS E VIRTUAIS DO GATEWAY ---
    // As classes filhas (ECU) herdam essa funcionalidade pronta.
    // Elas podem sobrescrever (override) se precisarem de um comportamento diferente.

    virtual void registerComponent(int component_id) {
        this->connected_components.push_back(component_id);
        std::cout << "[" << this->getId() << "] Componente " << component_id << " registrado no Gateway." << std::endl;
    }

    virtual void unregisterComponent(int component_id) {
        this->connected_components.erase(
            std::remove(this->connected_components.begin(), this->connected_components.end(), component_id),
            this->connected_components.end()
        );
        std::cout << "[" << this->getId() << "] Componente " << component_id << " removido do Gateway." << std::endl;
    }

    virtual void addMessageHandler(const std::string& message_type, std::function<void(const Message&)> handler) {
        this->message_handlers[message_type] = handler;
    }

    virtual bool broadcast(const Message& msg) {
        // Apenas repassa o resultado (true/false) do send do communicator
        bool success = this->_communicator->send(&msg);
        if (!success) {
            std::cerr << "[" << this->getId() << "] Falha no broadcast do Gateway." << std::endl;
        }
        return success;
    }

    virtual const std::vector<int>& getConnectedComponents() const {
        return this->connected_components;
    }

    // ATENÇÃO: Note que os métodos initialize(), process(), shutdown() e handleMessage()
    // continuam sendo virtuais puros, pois não são implementados aqui.
    // Isso mantém a classe Gateway abstrata.

protected:
    // Os membros de dados que suportam a funcionalidade do Gateway
    std::map<std::string, std::function<void(const Message&)>> message_handlers;
    std::vector<int> connected_components;
};