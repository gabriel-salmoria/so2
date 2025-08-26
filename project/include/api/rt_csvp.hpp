#ifndef RT_CSVP_HPP
#define RT_CSVP_HPP

#include "api/protocol.hpp"
#include "api/nic.hpp"

// RT_CSVP é a implementação concreta do template Protocol.
// Ele herda de Protocol<NIC>, especificando que usará a sua classe NIC.
class RT_CSVP : public Protocol<NIC> {
public:
    // O construtor passa o ponteiro da NIC para a classe base Protocol
    // e também passa o número do protocolo que ele representa, lido do Traits.
    RT_CSVP(NIC* nic);

    // --- Implementação dos Métodos Virtuais Puros da Classe Protocol ---

    // Constrói e envia um pacote do nosso protocolo.
    int send(Address from, Address to, const void* data, unsigned int size) override;

    // Extrai dados de um buffer recebido do nosso protocolo.
    int receive(Buffer* buf, Address& from, void* data, unsigned int size) override;

    // Simplesmente chama o free do NIC
    void free(Buffer* buf);
};

#endif // RT_CSVP_HPP
