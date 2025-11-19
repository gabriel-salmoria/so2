#pragma once

#include <arpa/inet.h>

#include "helpers/observer_interfaces.hpp"
#include "api/nic.hpp"


// Forward-declara a classe NIC para evitar dependências circulares de includes.
class NIC;

// Communication Protocol
template <typename TheNIC, typename DerivedProtocol>
class Protocol : public TheNIC::Observer
{
public:
    // --- Definições de Tipo ---
    typedef typename TheNIC::Address Physical_Address;
    typedef unsigned short Port;
    using MessagePacket = ::MessagePacket;

    // Corrige os nomes para corresponder ao observer_interfaces.hpp
    typedef Concurrent_Observer<MessagePacket*, Port> Observer;
    typedef Concurrent_Observed<MessagePacket*, Port> Observed;

    // A MTU do payload deste protocolo é a MTU da NIC menos o nosso header.
    static const unsigned int MTU = TheNIC::MTU;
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

        Physical_Address _paddr;
    private:
        Port _port;
    };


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
    virtual int receive(MessagePacket* buf, Address& from, void* data, unsigned int size) = 0;

    // Métodos para o Communicator se registrar
    void attach(Observer* obs, Port port) {
        _observed.attach(obs, port);
    }
    void detach(Observer* obs, Port port) {
        _observed.detach(obs, port);
    }

private:
    // O método update() é chamado pela NIC quando um pacote chega.
    void update(typename TheNIC::Protocol_Number prot, MessagePacket* buf_ptr) override {
        (void)prot;
        MessagePacket* buf = buf_ptr;

        if (static_cast<DerivedProtocol*>(this)->process(buf)) {
            return;
        }

        if (!_observed.notify((Port)1, buf)) {
            _nic->free(buf);
        }
    }
};
