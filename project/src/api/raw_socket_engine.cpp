#include "api/raw_socket_engine.hpp"

#include <iostream>

#include <cstring>
#include <cstdio>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <arpa/inet.h>

// A lógica de inicialização do socket agora é da RawSocketEngine
RawSocketEngine::RawSocketEngine() {
    // 1. Inicia o socket raw
    _socket_fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (_socket_fd < 0) {
        perror("Error in socket initialization");
        throw std::runtime_error("Failed to initialize raw socket.");
    }

    // 2. Obtém o índice da interface de rede "eth0"
    _interface_index = if_nametoindex("eth0");
    if (_interface_index == 0) {
        perror("Failed to get interface index for 'eth0'");
        close(_socket_fd);
        throw std::runtime_error("Failed to get interface index.");
    }

    // 3. Prepara a estrutura de endereço para binding
    struct sockaddr_ll socket_address;
    memset(&socket_address, 0, sizeof(socket_address));
    socket_address.sll_family = AF_PACKET;
    socket_address.sll_protocol = htons(ETH_P_ALL);
    socket_address.sll_ifindex = _interface_index;

    // 4. Faz o bind do socket com a interface
    if (bind(_socket_fd, (struct sockaddr*)&socket_address, sizeof(socket_address)) < 0) {
        perror("Failed to bind socket to interface 'eth0'");
        close(_socket_fd);
        throw std::runtime_error("Failed to bind socket.");
    }

    _mac_address = get_self_mac_address();

    // Inicializa o pool de buffers
    for (unsigned int i = 0; i < NUM_BUFFERS; ++i) {
        // Cria um obejto Buffer, no qual passa é armazenado no frame_memory(um bloco de memoria ja alocado)
        // o ponteiro daquele buffer é guardado no buffer_wrappers
        _buffer_wrappers[i] = Engine::Buffer(&_frame_memory[i], sizeof(Ethernet::Frame));
        // Fila de buffer livres
        _free_buffers.push(&_buffer_wrappers[i]);
    }
}

RawSocketEngine::~RawSocketEngine() {
    if (_socket_fd >= 0) {
        close(_socket_fd);
        fprintf(stdout, "Socket closed successfully.");
    } else {
        fprintf(stderr, "Failed closing socket, beware of memory leaks.");
    }
}


Engine::Buffer* RawSocketEngine::alloc(Engine::Address dst, Engine::Protocol_Number prot, unsigned int size) {
    // Garante que o tamanho do payload solicitado + cabeçalho não passa o tamanho de um Frame
    if (size > NIC::MTU) {
        return nullptr;
    }
    // Protege o pool_mutex com lock para que não tenha acesso simultaneo
    Engine::Buffer* buf = nullptr;
    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        // Verifica se há buffer disponivel
        if (_free_buffers.empty()) {
            return nullptr;
        }
        // Pega o buffer livre da frente da fila
        buf = _free_buffers.front();
        _free_buffers.pop();

        // Pega o ponteiro dentro do buffer para ser o Frame
        Ethernet::Frame* frame_ptr = buf->data();
        // Prepara já p cabeçalho do frame com destino, mac_address e protocolo
        frame_ptr->mac_destination = dst;
        frame_ptr->mac_source = _mac_address;
        frame_ptr->protocol = htons(prot);
        // Define o novo tamanho
        buf->size(sizeof(Ethernet::Header) + size);

        return buf;
    }
}

// Recebe um buffer livre e adicione de volta a fila
void RawSocketEngine::free(Engine::Buffer* buf) {
    if (!buf) return;
    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        _free_buffers.push(buf);
    }
}

int RawSocketEngine::send(const void* data, unsigned int size) {
    // Mesma implementação do seu código original
    struct sockaddr_ll dest_address;
    memset(&dest_address, 0, sizeof(dest_address));
    dest_address.sll_ifindex = _interface_index;
    dest_address.sll_halen = ETH_ALEN;
    memcpy(&dest_address.sll_addr, data, ETH_ALEN);

    int bytes_sent = sendto(_socket_fd, data, size, 0,
                            (struct sockaddr*)&dest_address, sizeof(dest_address));

    if (bytes_sent < 0) {
        perror("Error sending packet");
    }

    return bytes_sent;
}

int RawSocketEngine::receive(void* data, unsigned int size) {
    // Mesma implementação do seu código original
    memset(data, 0, size);
    struct sockaddr saddr;
    socklen_t saddr_len = sizeof(saddr);

    int bytes_read = recvfrom(_socket_fd, data, size, 0, &saddr, &saddr_len);

    if (bytes_read < 0) {
        perror("Error in receiving data");
        return -1;
    }
    return bytes_read;
}

// let the mac be here for now, will still be used for the engine rn.
Engine::Address RawSocketEngine::get_self_mac_address() {
    char interface_name[] = "eth0";

    char path[256];
    snprintf(path, sizeof(path), "/sys/class/net/%s/address", interface_name);

    FILE* f = fopen(path, "r");
    if (!f) {
        perror("NIC Error: Nao foi possivel abrir o arquivo de MAC address");
        throw std::runtime_error("Falha ao abrir o arquivo de endereço MAC.");
    }

    unsigned int mac_parts[6];
    Engine::Address self_address;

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
