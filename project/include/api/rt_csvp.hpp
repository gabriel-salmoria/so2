#ifndef RT_CSVP_HPP
#define RT_CSVP_HPP

#include "api/protocol.hpp"
#include "api/nic.hpp"
#include "api/buffer.hpp"
#include <unordered_map>

#define INTERNAL_PORT 0x1000 // comunicação interna
#define EXTERNAL_PORT 0X2000 // comunicação externa



// RT_CSVP é a implementação concreta do template Protocol.
// Ele herda de Protocol<NIC>, especificando que usará a sua classe NIC.
class RT_CSVP : public Protocol<NIC> {
public:
    // O construtor passa o ponteiro da NIC para a classe base Protocol
    // e também passa o número do protocolo que ele representa, lido do Traits.


    // construtor nic unica
    RT_CSVP(NIC* nic);

    // construtor multipas nics
    RT_CSVP(NIC* nic_shared_memory, NIC* nic_raw_socket);

    ~RT_CSVP();

    // --- Implementação dos Métodos Virtuais Puros da Classe Protocol ---

    // Constrói e envia um pacote do nosso protocolo.
    int send(Address from, Address to, const void* data, unsigned int size) override;

    // Extrai dados de um buffer recebido do nosso protocolo.
    int receive(Buffer* buf, Address& from, void* data, unsigned int size) override;

    // Simplesmente chama o free do NIC
    void free(Buffer* buf);


    // --- Métodos para configuração de roteamento

    // define qual NIC usar para cada tipo de mensagem (definição feita por indice)
    void set_routing_policy(MessageType type, uint16_t nic_index);
    // classifica a mensagem com base nos endereços de origem e destino
    MessageType classify_by_address(const Address& to);

    private:

    std::vector<NIC*> nics_; // lista de nics disponiveis (0: shared memory, 1: raw socket)

    // Mapeamento de políticas de roteamento: tipo de Mensagem -> Índice da NIC em nics_
    std::unordered_map<MessageType, uint16_t> routing_policy_;
    
 
    
    // Estrutura do header do protocolo
    struct Header {
        uint16_t source_port;
        uint16_t dest_port;
    };

    // usar a struc com esse __attribute__ garante que o gcc não vai adicionar
    // padding (usar o minimo de memória possível), mas com isso, perdemos um pouco de velocidade
    
    //    struct Header {
    //    uint16_t source_port;
    //    uint16_t dest_port;
    //} __attribute__((packed));
        // Métodos auxiliares
    NIC* select_nic_by_message_type(MessageType type);


};

#endif // RT_CSVP_HPP
