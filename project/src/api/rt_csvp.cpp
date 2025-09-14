#include "api/rt_csvp.hpp"
#include "api/traits.hpp"
#include <arpa/inet.h> // Para htons, ntohs
#include <cstring>     // Para memcpy

// O construtor da classe filha (RT_CSVP) chama o construtor da classe base (Protocol).
// Ele passa o ponteiro da NIC e o número do protocolo obtido do Traits.hpp.
RT_CSVP::RT_CSVP(NIC* nic)
    : Protocol<NIC>(nic, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER)
{
}

// Implementação do método de envio (top-down)
int RT_CSVP::send(Address& from, Address& to, const void* data, unsigned int size) {
    // 1. Aloca um buffer da NIC. O alloc da NIC já preenche o header do Ethernet.
    // O tamanho total é o do nosso header de protocolo + o payload.
    unsigned int packet_size = sizeof(Header) + size;
    Buffer buf = _nic->alloc(to.paddr(), Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER, packet_size);
    std::cout << "[RT_CSVP] send: Allocated buffer at " << buf << " for packet size " << packet_size << std::endl;
    if (!buf) {
        return -1; // Falha ao alocar
    }

    // 2. Pega um ponteiro para a área de payload do frame Ethernet.
    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        _nic->free(buf);
        return -1;
    }

    // 3. Constrói o nosso header de protocolo (RT_CSVP) nesse payload.
    Header* proto_header = static_cast<Header*>(payload_ptr);
    proto_header->source_port = htons(from.port());
    proto_header->dest_port = htons(to.port());

    // 4. Copia os dados da aplicação (o payload final) para o espaço logo após o nosso header.
    void* data_ptr = reinterpret_cast<void*>(proto_header + 1);
    memcpy(data_ptr, data, size);

    buf->set_payload_size(sizeof(Header) + size);

    // 5. Envia o buffer completo usando a NIC.
    return _nic->send(buf);
}

// Extração de dados de um buffer recebido
int RT_CSVP::receive(Buffer buf, Address& from, void* data, unsigned int size) {
    if (!buf) {
        return -1;
    }

    // 1. Obtém o payload do buffer através da interface.
    void* payload_ptr = buf->get_payload_ptr();
    std::cout << "[RT_CSVP] receive: payload_ptr = " << payload_ptr << std::endl;
    if (!payload_ptr) {
        std::cout << "[RT_CSVP] receive: payload_ptr is null, returning -1." << std::endl;
        return -1;
    }

    // 2. Obtém os headers do nosso protocolo.
    Header* proto_header = static_cast<Header*>(payload_ptr);

    // 3. Constrói o endereço de origem completo (MAC da camada de enlace + Porta da nossa camada).
    from = Address(buf->get_source_mac(), ntohs(proto_header->source_port));

    // 4. Calcula o tamanho do payload da aplicação.
    unsigned int total_header_size = sizeof(Header);
    int app_payload_size = buf->get_payload_size() - total_header_size;
    std::cout << "[RT_CSVP] receive: Application payload size = " << app_payload_size << std::endl;
    std::cout << "[RT_CSVP] receive: Requested size = " << size << std::endl;
    if (app_payload_size < 0) {
        app_payload_size = 0;
    }

    // 5. Copia os dados da aplicação para o buffer do utilizador.
    unsigned int copy_size = (static_cast<unsigned int>(app_payload_size) > size) ? size : app_payload_size;
    std::cout << "[RT_CSVP] receive: payload_ptr = " << payload_ptr << std::endl;
    if (copy_size > 0) {
        void* data_ptr = reinterpret_cast<void*>(proto_header + 1);
        memcpy(data, data_ptr, copy_size);
    }

    std::cout << "[RT_CSVP] receive: Copied " << copy_size << " bytes to user buffer." << std::endl;

    return copy_size;
}

// Passa para o free do NIC
void RT_CSVP::free(Buffer buf) {
    _nic->free(buf);
}
