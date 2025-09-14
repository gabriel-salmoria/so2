#ifndef PROTOCOL_HPP
#define PROTOCOL_HPP

#include "ethernet.hpp"
#include <iostream>
#include "observer_interfaces.hpp"
#include "nic.hpp" // Incluir NIC para ter a definição de TheNIC::Buffer
#include <arpa/inet.h>

// Forward-declara a classe NIC para evitar dependências circulares de includes.
class NIC;

// Communication Protocol
template <typename TheNIC>
class Protocol : public TheNIC::Observer
{
public:
    // --- Definições de Tipo ---
    typedef typename TheNIC::Buffer Buffer;
    typedef typename TheNIC::Address Physical_Address;
    typedef unsigned short Port;

    // Corrige os nomes para corresponder ao observer_interfaces.hpp
    typedef Concurrent_Observer<Buffer, Port> Observer;
    typedef Concurrent_Observed<Buffer, Port> Observed;

    // --- Estrutura do Header ---
    // A definição completa do Header deve vir ANTES de ser usada em sizeof().
    struct Header {
        Port source_port;
        Port dest_port;
        // Outros campos do protocolo podem ser adicionados aqui.
    } __attribute__((packed));

    // A MTU do payload deste protocolo é a MTU da NIC menos o nosso header.
    static const unsigned int MTU = TheNIC::MTU - sizeof(Header);
    typedef unsigned char Data[MTU];

    // --- Endereçamento do Protocolo ---
    class Address
    {
    public:
        Address(Physical_Address paddr = Physical_Address(), Port port = 0)
            : _paddr(paddr), _port(port) {}

        operator bool() const { return _paddr || _port; }
        bool operator==(const Address& other) const {
            return (_paddr == other._paddr) && (_port == other._port);
        }

        Physical_Address paddr() const { return _paddr; }
        Port port() const { return _port; }

    private:
        Physical_Address _paddr;
        Port _port;
    };

    // --- Estrutura do Pacote ---
    class Packet : public Header
    {
    public:
        Packet() = default;
        Header* header() { return this; }
        template<typename T>
        T* data() { return reinterpret_cast<T*>(&_data); }

    private:
        Data _data;
    } __attribute__((packed));


protected:
    // O construtor é protegido; apenas classes filhas (como RT_CSVP) podem chamá-lo.
    Protocol(TheNIC* nic, typename TheNIC::Protocol_Number proto_id) : _nic(nic) {
        _nic->attach(this, proto_id);
    }
    TheNIC* _nic;
    Observed _observed; // Cada instância do protocolo tem sua própria lista de observers.

public:
    virtual ~Protocol() = default;

    // Métodos a serem implementados pela classe concreta (ex: RT_CSVP)
    virtual int send(Address& from, Address& to, const void* data, unsigned int size) = 0;
    virtual int receive(Buffer buf, Address& from, void* data, unsigned int size) = 0;

    // Métodos para o Communicator se registrar
    void attach(Observer* obs, Port port) {
        _observed.attach(obs, port);
    }
    void detach(Observer* obs, Port port) {
        _observed.detach(obs, port);
    }

private:
    // O método update() é chamado pela NIC quando um pacote chega.
        void update(typename TheNIC::Protocol_Number prot, Buffer buf_ptr) override {
        (void)prot;
        Buffer buf = buf_ptr; // Obtém o AbstractBuffer* real

        // Agora usamos os métodos da interface para aceder ao payload.
        void* payload = buf->get_payload_ptr();
        if (!payload) {
            _nic->free(buf);
            return;
        }

        Header* header = static_cast<Header*>(payload);
        Port dest_port = ntohs(header->dest_port);

        std::cout << "Protocol: Pacote recebido para a porta " << (int)dest_port << std::endl;

        // O notify do nosso Observed interno espera um ponteiro para os dados (AbstractBuffer**).
        if (!_observed.notify((Port)1, buf)) {
            std::cout << "Protocol: Nenhum observer para a porta " << (int)dest_port << ", liberando buffer." << std::endl;
            _nic->free(buf);
        }
    }
};

#endif // PROTOCOL_HPP
