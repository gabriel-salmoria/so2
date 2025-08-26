#include "ethernet.hpp"
#include "observer_interfaces.hpp"

#ifndef PROTOCOL_H
#define PROTOCOL_H

// Forward declarations for dependencies
template<typename T> class Traits;
template<typename T, typename P> class Conditional_Data_Observer;
template<typename T, typename P> class Conditionally_Data_Observed;


// Communication Protocol
template <typename NIC>
class Protocol : private NIC::Observer
{
public:
    static const typename NIC::Protocol_Number PROTO =
        Traits<Protocol<NIC>>::ETHERNET_PROTOCOL_NUMBER;

    typedef typename NIC::Buffer Buffer;
    typedef typename NIC::Address Physical_Address;

    // FIXME: define Port according to your NIC or upper layer
    typedef unsigned short Port;

    // typedef Conditional_Data_Observer<Buffer, Port> Observer;
    // typedef Conditionally_Data_Observed<Buffer, Port> Observed;

    //correção:
    typedef Concurrent_Observer<Buffer, Port> Observer;
    typedef Concurrent_Observed<Buffer, Port> Observed;

    class Address
    {
    public:
        struct Null {}; // tag type instead of "enum Null"

        Address();
        Address(const Null &);
        Address(Physical_Address paddr, Port port);

        operator bool() const {
            return (_paddr || _port);
        }

        bool operator==(Address a) {
            return (_paddr == a._paddr) && (_port == a._port);
        }

        Physical_Address paddr() const { return _paddr; }
        Port port() const { return _port; } 
    private:
        Physical_Address _paddr;
        Port _port;
    };

    class Header; // forward-declared

    static const unsigned int MTU = NIC::MTU - sizeof(Header);
    typedef unsigned char Data[MTU];

    class Packet : public Header
    {
    public:
        Packet();
        Header * header();
        template<typename T>
        T * data() { return reinterpret_cast<T *>(&_data); }

    private:
        Data _data;
    } __attribute__((packed));

protected:
    Protocol(NIC * nic) : _nic(nic) { _nic->attach(this, PROTO); }

public:
    ~Protocol() { _nic->detach(this, PROTO); }

    static int send(Address from, Address to, const void * data, unsigned int size);
    static int receive(Buffer * buf, Address from, void * data, unsigned int size);

    static void attach(Observer * obs, Address address);
    static void detach(Observer * obs, Address address);

    // Buffer * buf = NIC::alloc(to.paddr, PROTO, sizeof(Header) + size)
    // NIC::send(buf)
    // unsigned int s = NIC::receive(buf, &from.paddr, &to.paddr, data, size)
    // NIC::free(buf)
    // return s;

private:
    virtual void update(
        typename NIC::Observed * obs,
        typename NIC::Protocol_Number prot,
        Buffer * buf
    ) {
        if(!_observed.notify(buf)) // should call receive(...)
            _nic->free(buf);
    }

    NIC * _nic;
    static Observed _observed; // usually a singleton
};

#endif // PROTOCOL_H
