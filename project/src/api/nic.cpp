#include "api/nic.hpp"
#include <iostream>
#include <cstring>
#include <cstdio>       // Para fopen, fscanf, fclose
#include <arpa/inet.h>  // Para htons e ntohs

// --- Construtor e Destrutor ---

NIC::NIC()
    // A lista de inicialização de membros é a forma correta em C++ de inicializar
    // os membros da classe antes do corpo do construtor ser executado.
    : _mac_address(),
      _receive_thread(),
      _running(true)
{
    // Obtém o endereço MAC da própria interface e o armazena.
    _mac_address = get_self_mac_address("eth0");
    //std::cout << "NIC inicializada. Endereço MAC: " << _mac_address.to_string() << std::endl;

    // Pre-popula a lista de buffers livres com todos os buffers pré-alocados.
    for (unsigned int i = 0; i < NUM_BUFFERS; ++i) {
        _buffer_wrappers[i] = Buffer(&_frame_memory[i], Ethernet::MAX_ETHER_PACKET_SIZE);
        _free_buffers.push(&_buffer_wrappers[i]);
    }

    // Inicia a thread interna de recebimento que rodará em background.
    // Esta é a thread que "observa" a Engine.
    _receive_thread = std::thread(&NIC::receive_thread_loop, this);
}

NIC::~NIC() {
    _running = false; // Sinaliza para a thread terminar
    if (_receive_thread.joinable()) {
        // Em um cenário real, seria necessário um mecanismo para desbloquear a chamada
        // do receive() da engine (ex: fechar o socket) para garantir que a thread termine.
        _receive_thread.join();
    }
}

// --- Thread de Recebimento (O Coração do Padrão Observer) ---

void NIC::receive_thread_loop() {
    std::cout << "NIC: Thread de recebimento iniciada." << std::endl;
    while (_running) {
        // 1. Pega um buffer vazio do pool para usar no recebimento.
        Buffer* buf = alloc(Address(), 0, 0);
        if (!buf) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10)); // Pool vazio, aguarda um pouco
            continue;
        }

        // 2. Bloqueia e espera por um pacote da engine.
        // Usa Engine::receive para resolver o problema de "name hiding".
        int bytes_read = Engine::receive(buf->data(), buf->capacity());

        if (bytes_read > 0) {
            // 3. Define o tamanho lógico do buffer para o número de bytes realmente lidos.
            buf->size(bytes_read);

            // 4. Inspeciona o frame para descobrir o número do protocolo (a "condição").
            Ethernet::Frame* frame = buf->data();
            Protocol_Number proto = ntohs(frame->protocol);

            // 5. O PASSO CHAVE: Notifica todos os observers (Protocolos) inscritos para este protocolo.
            // Isso chama o método update() da camada de Protocolo.
            bool delivered = Observed::notify(proto, buf);

            // Se nenhum observer estava escutando, nós devemos liberar o buffer.
            if (!delivered) {
                free(buf);
            }
        } else {
            // Se o receive falhou ou deu timeout, apenas devolve o buffer para o pool.
            free(buf);
        }
    }
    std::cout << "NIC: Thread de recebimento finalizada." << std::endl;
}

// --- Métodos de Envio ---

// Envio de frame com gerenciamento de buffer automatico (Interface de Conveniência)
int NIC::send(Address dest, Protocol_Number prot, const void* data, unsigned int size) {
    Buffer* buf = this->alloc(dest, prot, size);
    if (!buf) {
        std::cerr << "NIC Error: Falha ao alocar buffer para envio." << std::endl;
        return -1;
    }
    Ethernet::Frame* frame_ptr = buf->data();
    memcpy(frame_ptr->payload, data, size);
    return this->send(buf);
}

// Envio efetivo de pacote ethernet com buffer (Interface de Alta Performance)
int NIC::send(Buffer* buf) {
    if (!buf) {
        return -1;
    }
    // Usa Engine::send para resolver o problema de "name hiding".
    int bytes_sent = Engine::send(buf->data(), buf->size());
    this->free(buf); // O buffer é sempre liberado após o envio.
    return bytes_sent;
}


// --- Métodos de Gerenciamento de Buffer ---

NIC::Buffer* NIC::alloc(Address dst, Protocol_Number prot, unsigned int size) {
    if (size > Ethernet::MAX_ETHER_PACKET_SIZE - sizeof(Ethernet::Header)) {
        return nullptr;
    }
    Buffer* buf = nullptr;
    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        if (_free_buffers.empty()) {
            return nullptr;
        }
        buf = _free_buffers.front();
        _free_buffers.pop();
    }
    Ethernet::Frame* frame_ptr = buf->data();
    frame_ptr->mac_destination = dst;
    frame_ptr->mac_source = _mac_address;
    frame_ptr->protocol = htons(prot);
    buf->size(sizeof(Ethernet::Header) + size);
    return buf;
}

void NIC::free(Buffer* buf) {
    if (!buf) return;
    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        _free_buffers.push(buf);
    }
}

// --- Métodos Receive (Utilitários) ---

// Este método extrai dados de um buffer já recebido.
int NIC::receive(Buffer* buf, Address* src, Address* dst, void* data, unsigned int max_size) {
    if (!buf || !buf->data()) {
        return -1;
    }
    Ethernet::Frame* frame_ptr = buf->data();
    if (src) *src = frame_ptr->mac_source;
    if (dst) *dst = frame_ptr->mac_destination;

    unsigned int header_size = sizeof(Ethernet::Header);
    int payload_size = buf->size() - header_size;
    if (payload_size < 0) payload_size = 0;

    unsigned int copy_size = (payload_size > max_size) ? max_size : payload_size;
    if (copy_size > 0) {
        memcpy(data, frame_ptr->payload, copy_size);
    }
    return copy_size;
}

// A versão simples de receive não é implementada no modelo observer.
// A aplicação final usará o receive() do Communicator.
int NIC::receive(Address& src, Protocol_Number& prot, void* data, unsigned int max_size) {
    (void)src; (void)prot; (void)data; (void)max_size; // Evita warnings de "unused parameter"
    std::cerr << "NIC::receive(Address&, ...) is not supported in the observer model." << std::endl;
    return -1;
}


// --- Função Auxiliar ---

NIC::Address NIC::get_self_mac_address(const char* interface_name) {
    char path[256];
    snprintf(path, sizeof(path), "/sys/class/net/%s/address", interface_name);

    FILE *f = fopen(path, "r");
    if (!f) {
        perror("NIC Error: Nao foi possivel abrir o arquivo de MAC address");
        throw std::runtime_error("Falha ao abrir o arquivo de endereço MAC.");
    }

    unsigned int mac_parts[6];
    Address self_address;

    if (fscanf(f, "%02x:%02x:%02x:%02x:%02x:%02x",
               &mac_parts[0], &mac_parts[1], &mac_parts[2],
               &mac_parts[3], &mac_parts[4], &mac_parts[5]) == 6) {
        for (int i = 0; i < 6; ++i) {
            self_address.bytes[i] = static_cast<uint8_t>(mac_parts[i]);
        }
    } else {
        fclose(f);
        throw std::runtime_error("Falha ao ler o endereço MAC do arquivo.");
    }

    fclose(f);
    return self_address;
}


Ethernet::Address const &NIC::address(){
    return _mac_address_source;
}
