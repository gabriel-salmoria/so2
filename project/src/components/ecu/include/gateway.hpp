#pragma once

#include "component.hpp"
#include <map>
#include <functional>

template<typename Protocol>
class Gateway : public Component<Protocol> {
protected:
    std::map<std::string, std::function<void(const Message&)>> message_handlers; // associa tipos de mensagem a funções de processamento
    std::vector<std::string> connected_components; // lista de ID's dos componentes ligados ao gateway

public:
    Gateway(const std::string& gateway_id, Communicator<Protocol>* comm)
        : Component<Protocol>(gateway_id, "GATEWAY", comm) {}
    
    virtual ~Gateway() = default;
    
    // métodos específicos de gateway
    virtual void registerComponent(const std::string& component_id) {
        connected_components.push_back(component_id);
        std::cout << "[" << this->id << "] Componente registrado: " << component_id << std::endl;
    }
    
    virtual void unregisterComponent(const std::string& component_id) {
        auto it = std::find(connected_components.begin(), connected_components.end(), component_id);
        if (it != connected_components.end()) {
            connected_components.erase(it);
            std::cout << "[" << this->id << "] Componente removido: " << component_id << std::endl;
        }
    }
    
    virtual void addMessageHandler(const std::string& message_type, 
                                 std::function<void(const Message&)> handler) {
        message_handlers[message_type] = handler;
    }
    
    virtual void broadcast(const Message& msg) {
        if (this->communicator->send(&msg)) {
            std::cout << "[" << this->id << "] Mensagem broadcast enviada" << std::endl;
        }
    }
    
    const std::vector<std::string>& getConnectedComponents() const {
        return connected_components;
    }
};