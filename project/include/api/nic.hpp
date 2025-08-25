#ifndef NIC_HPP
#define NIC_HPP

#include "ethernet.hpp"
#include "observer_interfaces.hpp"
#include "protocol.hpp"
#include "engine.hpp"


// Como não estamos usando Observer, a NIC não precisa ser um template complexo
// Ela pode usar a SocketEngine diretamente por enquanto.



class NIC : public Ethernet,
            // public Conditional_Data_Observed<Buffer<Ethernet::Frame>>,
            private Engine  {


    typedef Ethernet::Address Address;
    typedef Ethernet::Protocol Protocol_Number;

    // typedef Buffer<Ethernet::Frame> Buffer;

    // typedef Conditional_Data_Observer<Buffer<Ethernet::Frame>, Ethernet::Protocol> Observer;
    // typedef Conditionally_Data_Observed<Buffer<Ethernet::Frame>, Ethernet::Protocol> Observed;

public:

    // algum valor estático pelo momento, eventualmente será calculado com base no
    // tamanho do pacote e cabeçalho.
    static const unsigned int BUFFER_SIZE = 1000;


public:
    NIC(Engine* engine);
    ~NIC();

    // Envia um quadro Ethernet
    int send(Address dest, Protocol prot, const void* data, unsigned int size);

    // Recebe um quadro Ethernet (bloqueante)
    int receive(Address& src, Protocol& prot, void* data, unsigned int max_size);


    // Buffer * alloc(Address dst, Protocol_Number prot, unsigned int size);
    // void free(Buffer * buf);

    // int send(Buffer * buf);
    // int receive(Buffer * buf, Address * src, Address * dst, void * data, unsigned int size);

    const Address & address();
    void address(Address address);

    // const Statistics & statistics();

    // void attach(Observer * obs, Protocol_Number prot); // possibly inherited
    // void detach(Observer * obs, Protocol_Number prot); // possibly inherited



private:
    Engine* _engine;  // A NIC usa uma Engine para o transporte
    Address _mac_address_source; // Endereço MAC da própria NIC, lido uma vez

    // nao implementados ainda
    // Statistics _statistics;
    // Buffer _buffer[BUFFER_SIZE];
};

#endif
