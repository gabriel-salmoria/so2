#ifndef RT_CSVP_HPP
#define RT_CSVP_HPP

#include "protocol.hpp"
#include "nic.hpp"
#include <arpa/inet.h> // Para htons e ntoohs

// Este é o cabeçalho que seu protocolo adicionará ao payload do Ethernet.
struct RT_CSVP_Header {
    Protocol<NIC>::Port source_port;
    Protocol<NIC>::Port dest_port;
} __attribute__((packed));

// RT_CSVP é a implementação concreta do template Protocol
class RT_CSVP : public Protocol<NIC> {
public:
    // O construtor é responsável por ligar esta camada à NIC
    RT_CSVP(NIC* nic);
    ~RT_CSVP();

    // API Pública e Estática
    static int send(Address from, Address to, const void* data, unsigned int size);
    static int receive(Buffer* buf, Address& from, void* data, unsigned int size);
    static void attach(Observer* obs, Address address);
    static void detach(Observer* obs, Address address);

private:
    // O método update é chamado pela camada NIC quando um pacote para nosso protocolo chega.
    // Ele precisa ser 'protected' e 'virtual' na classe base (Protocol).
    void update(typename NIC::Observed* obs, typename NIC::Protocol_Number prot, Buffer* buf) override;

    // Ponteiro estático para a NIC e objeto Observed estático para os Communicators
    static NIC* _nic;
    static Observed _observed;
};

#endif // RT_CSVP_HPP