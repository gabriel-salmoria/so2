#pragma once


#include <thread>

#include "helpers/traits.hpp"
#include "helpers/ethernet.hpp"
#include "helpers/packets.hpp"
#include "helpers/observer_interfaces.hpp"
#include "api/engine.hpp"

// Forward-declare o template do Protocolo para quebrar dependências circulares de includes
template <typename T, typename U>
class Protocol;

// Herda de Ethernet (para definições), Concurrent_Observed (para ser um "publisher")
// e private Engine (para usar a engine internamente sem expor seus métodos).
class NIC : public Concurrent_Observed<MessagePacket*, Ethernet::Protocol>,
            public Ethernet

{
public:
    static const unsigned int MTU = sizeof(Ethernet::Frame) - sizeof(Ethernet::Header);

    // --- Definições de Tipo ---
    typedef Ethernet::Address Address;
    typedef Ethernet::Protocol Protocol_Number;
    typedef Concurrent_Observer<MessagePacket*, Protocol_Number> Observer;
    typedef Concurrent_Observed<MessagePacket*, Protocol_Number> Observed;

private:
    Engine* _engine; // Engine genérica pode ser qualquer uma das duas

    // A thread dedicada que ficará escutando por pacotes da Engine em background
    std::thread _receive_thread;

    // Flag para controlar o ciclo de vida da thread de recebimento
    bool _running = true;

public:
    NIC(Engine* engine);
    ~NIC();

    // Aloca um buffer para receber/enviar mensagens
    MessagePacket* alloc(Address dst, Protocol_Number prot, unsigned int size);
    // Libera um buffer, devolvendo-o para o pool
    void free(MessagePacket* buf);
    // Envia um buffer previamente alocado e preenchido
    int send(MessagePacket* buf);
    // Extrai dados de um buffer previamente recebido
    int receive(MessagePacket* , Address* src, Address* dst, void* data, unsigned int size);


    // --- Interface de Conveniência (gerenciamento de buffer automático) ---
    // Envia um quadro Ethernet
    int send(Address dest, Protocol_Number prot, const void* data, unsigned int size);
    // Recebe um quadro Ethernet
    int receive(Address& src, Protocol_Number& prot, void* data, unsigned int max_size);


    // --- Gerenciamento de Observers ---
    // Métodos para que a camada de Protocolo possa se inscrever (attach) e cancelar a inscrição (detach)
    // para receber notificações de pacotes.
    void attach(Observer* obs, Protocol_Number prot) {
        Observed::attach(obs, prot);
    }
    void detach(Observer* obs, Protocol_Number prot) {
        Observed::detach(obs, prot);
    }

    void block_peer(uint8_t peer_id);

    Ethernet::Address address() const;
private:
    // A função que executa em loop na thread dedicada de recebimento (_receive_thread)
    void receive_thread_loop();
    // Função auxiliar para obter o endereço MAC da própria interface de rede
    // Address get_self_mac_address(const char* interface_name);
};
