#include "api/nic.hpp"
#include "api/buffer.hpp"

#include <arpa/inet.h>  // Para htons e ntohs

#include <stdio.h>
#include <iostream>
#include <cstring>


NIC::NIC(Engine *engine) : _engine(engine) {
  // Lê o MAC da VM UMA VEZ e armazena
  FILE *f = fopen("/sys/class/net/eth0/address", "r");
  if (!f) {
    perror("NIC Error: Nao foi possivel capturar o MAC address da origem");
    return;
  }
  unsigned int mac_source_vm[6];

  if (fscanf(f, "%02x:%02x:%02x:%02x:%02x:%02x", &mac_source_vm[0],
             &mac_source_vm[1], &mac_source_vm[2], &mac_source_vm[3],
             &mac_source_vm[4], &mac_source_vm[5]) == 6) {
    for (int i = 0; i < 6; ++i) {
      _mac_address_source.bytes[i] = static_cast<uint8_t>(mac_source_vm[i]);
    }
  } else {
    perror("NIC Error: Erro ao ler MAC address");
  }
  fclose(f);

  // Pre-populate the free list with all our pre-allocated buffers
  for (unsigned int i = 0; i < NUM_BUFFERS; ++i) {
      // Initialize each wrapper to point to its corresponding memory block
      _buffer_wrappers[i] = Buffer(&_frame_memory[i], Ethernet::MAX_ETHER_PACKET_SIZE);
      // Add a pointer to this wrapper to the free list
      _free_buffers.push(&_buffer_wrappers[i]);
  }

  std::cout << "NIC inicializada com MAC de origem." << std::endl;
}

NIC::~NIC() {}

// Envio de frame com gerenciamento de buffer automatico
int NIC::send(Address dest, Protocol prot, const void* data, unsigned int size) {
    // Pega um buffer da pool de buffers
    Buffer* buf = this->alloc(dest, prot, size);
    if (!buf) {
        // Isso significa que a pool de buffers esta cheia ou a mensagem é muito grande
        std::cerr << "NIC Error: Failed to allocate buffer for sending." << std::endl;
        return -1;
    }

    // Pegue um ponteiro para a área de dados do pacote ethernet (payload)
    Ethernet::Frame* frame_ptr = buf->data();
    void* payload_ptr = reinterpret_cast<void*>(frame_ptr->payload);

    // Copia os dados a serem transmitidos para o payload do frame
    memcpy(payload_ptr, data, size);

    // Envia o pacote efetivamente com o método in-place de buffer (ainda nessa camada)
    int bytes_sent = this->send(buf);

    // IMPORTANTE: O outro send(buf) libera o buffer, por isso aqui não libera

    return bytes_sent;
}

// Envio efetivo de pacote ethernet com buffer estatico para a Engine (supõe buffer ja preenchido)
int NIC::send(Buffer* buf) {
    if (!buf) {
        return -1; // Checa se não é um buffer nulo (não preenchido)
    }

    // Envia o pacote para a engine (lembrando que pacote deve estar pronto no buffer)
    int bytes_sent = _engine->send(buf->data(), buf->size()); // Tamanho definido no buffer aloc()

    // Libera o buffer para a pool
    this->free(buf);

    return bytes_sent;
}

// Recebe um pacote inteiramente
int NIC::receive(Address& src, Protocol& prot, void* data, unsigned int max_size) {
    // This assumes you have an internal mechanism (like a queue from our previous discussion)
    // that the NIC's receive thread populates. Let's call it _incoming_queue.

    // 1. Block and wait for a buffer to arrive from the internal receive thread.
    Buffer<Ethernet::Frame>* buf = _incoming_queue.pop(); // This would be a blocking call
    if (!buf) {
        return -1; // Error or shutdown
    }

    // Extrai as informações do header
    Ethernet::Frame* frame_ptr = buf->data();
    src = frame_ptr->mac_source;
    prot = ntohs(frame_ptr->protocol);

    // Calcula o tamanho do payload
    unsigned int header_size = sizeof(Ethernet::Header); // Assumindo que o header é só endereços e proto
    int payload_size = buf->size() - header_size;
    if (payload_size < 0) payload_size = 0;

    // Copia as informações do payload do buffer para a memória provida pelo usuário
    unsigned int copy_size = (payload_size > max_size) ? max_size : payload_size;
    memcpy(data, frame_ptr->payload, copy_size);

    // Devolve o buffer para a pool
    this->free(buf);

    return copy_size;
}

// Um método que escreve nos ponteiros que recebe toda a informação desempacotada do buffer recebido
int NIC::receive(Buffer* buf, Address* src, Address* dst, void* data, unsigned int max_size) {
  // Checa se o buffer recebido foi inicializado e preenchido
  if (!buf || !buf->data()) {
      return -1;
  }

    // Pega um ponteiro para o frame ethernet
    Ethernet::Frame* frame_ptr = buf->data();

    // Extrai as informações do header
    if (src) {
        *src = frame_ptr->mac_source;
    }
    if (dst) {
        *dst = frame_ptr->mac_destination;
    }

    // Calcula o tamanho do payload
    unsigned int header_size = sizeof(Ethernet::Header);
    int payload_size = buf->size() - header_size;
    if (payload_size < 0) {
        payload_size = 0;
    }

    // Copia o conteúdo do payload no buffer provido pelo usuario
    unsigned int copy_size = (payload_size > max_size) ? max_size : payload_size;
    if (copy_size > 0) {
        memcpy(data, frame_ptr->payload, copy_size);
    }

    // Esse método NÃO libera o buffer, isso é responsabilidade de quem o chama.

    return copy_size;
}

// Aloca um buffer para receber mensagem e retorna ponteiro para ele
Buffer<Ethernet::Frame> * NIC::alloc(Address dst, Protocol_Number prot, unsigned int size){
  // Inicializa um ponteiro para buffer
  Buffer* buf = nullptr;

  // REGIAO CRITICA: Entra na lista no anel de buffers para pegar um
  {
    std::lock_guard<std::mutex> lock(_pool_mutex);
    if (_free_buffers.empty()) {
        // Sem buffers livres!!! Problema critico
        return nullptr;
    }
    // Pega o proximo buffer livre
    buf = _free_buffers.front();
    _free_buffers.pop();
  }

  // Deixa o header do buffer pre-pronto
    Ethernet::Frame* frame_ptr = buf->data();
    frame_ptr->mac_destination = dst;
    frame_ptr->mac_source = _mac_address_source;
    frame_ptr->protocol = htons(prot); // Use htons to ensure network byte order

    // Atualiza o tamanho lógico do buffer para o tamanho já escrito
    buf->size(sizeof(Ethernet::Header) + size);

    // Retorna o ponteiro para o buffer recém alocado
    return buf;
}

// Retorna um buffer para uso futuro
void NIC::free(Buffer* buf) {
    if (!buf) return;

    // REGIAO CRITICA: Acessa pool de buffers para devolver um ja liberado
    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        _free_buffers.push(buf);
    } // Aqui libera o mutex
}
