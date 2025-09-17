
#include <stdexcept>
#include <iostream>
#include <cstring>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>


#include "api/raw_socket_engine.hpp"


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
    socket_address.sll_protocol = htons(Ethernet::RT_CSVP);
    socket_address.sll_ifindex = _interface_index;

    // 4. Faz o bind do socket com a interface
    if (bind(_socket_fd, (struct sockaddr*)&socket_address, sizeof(socket_address)) < 0) {
        perror("Failed to bind socket to interface 'eth0'");
        close(_socket_fd);
        throw std::runtime_error("Failed to bind socket.");
    }

    _mac_address = get_self_mac_address();

    for (unsigned int i = 0; i < NUM_BUFFERS; i++){
         new (&_buffer_pool[i]) EthernetFrameBuffer();
    }

    _pool_head = 16;
    _pool_tail = 0;
}

RawSocketEngine::~RawSocketEngine() {
    if (_socket_fd >= 0) {
        close(_socket_fd);
    } else {
    }
}


Engine::Buffer RawSocketEngine::alloc(Engine::Address dst, Engine::Protocol_Number prot, unsigned int size) {
    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        // Verifica se há buffer disponivel (cabeca e cauda na mesma posicao)
        if (_pool_tail == _pool_head and _pool_count.load() == NUM_BUFFERS) {
            return nullptr;
        }

        // Pega o buffer da posição da cauda.
        EthernetFrameBuffer* buf = &_buffer_pool[_pool_tail];
        // Avança a cauda, dando a volta no final do array.
        _pool_tail = (_pool_tail + 1) % NUM_BUFFERS;
        _pool_count.fetch_add(1);

        // Preenche os cabeçalhos
        buf->set_destination_mac(dst);
        buf->set_source_mac(_mac_address);
        buf->set_ether_type(htons(prot));
        buf->set_payload_size(size);

        return buf;
    }
}

void RawSocketEngine::free(Engine::Buffer buf) {
    if (!buf) {
        return;
    }

    EthernetFrameBuffer* concrete_buf = static_cast<EthernetFrameBuffer*>(buf);

    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        unsigned int next_head = (_pool_head + 1) % NUM_BUFFERS;
        if (next_head == _pool_tail and _pool_count.load() == 0) {
            return;
        }

        // Coloca o buffer de volta na posição da cabeça.
        _buffer_pool[_pool_head] = *concrete_buf;
        // Avança a cabeça, dando a volta no final do array.
        _pool_head = next_head;
        _pool_count.fetch_sub(1);
    }
}

int RawSocketEngine::send(Buffer buf) {
    EthernetFrameBuffer* concrete_buf = static_cast<EthernetFrameBuffer*>(buf);


    struct sockaddr_ll dest_address;
    memset(&dest_address, 0, sizeof(dest_address));
    dest_address.sll_ifindex = _interface_index;
    dest_address.sll_halen = ETH_ALEN;

    Ethernet::Address dest_mac = concrete_buf->get_destination_mac();
    memcpy(&dest_address.sll_addr, dest_mac.bytes, ETH_ALEN);

    int bytes_sent = sendto(_socket_fd, concrete_buf->get_frame_ptr(), concrete_buf->get_frame_size(), 0,
                            (struct sockaddr*)&dest_address, sizeof(dest_address));

    if (bytes_sent < 0) {
        perror("[RawSocketEngine] Erro ao enviar pacote");
    } else {
    }
    return bytes_sent;

    return sizeof(int);
}

int RawSocketEngine::receive(Buffer buf) {
    EthernetFrameBuffer* concrete_buf = static_cast<EthernetFrameBuffer*>(buf);
    void* frame_ptr = concrete_buf->get_frame_ptr();
    unsigned int max_size = sizeof(Ethernet::Frame);
    int bytes_read = 0;

    while (true) {
        bytes_read = recvfrom(_socket_fd, frame_ptr, max_size, 0, NULL, NULL);

        if (bytes_read <= 0) {
            // Erro ou timeout, sair do loop
            break;
        }

        Ethernet::Frame* frame = static_cast<Ethernet::Frame*>(frame_ptr);
        if (frame->mac_source != _mac_address) {
            // Pacote válido de outra máquina, sair do loop para o processar
            break;
        }
        // Se o pacote for nosso, ignorar e continuar no loop
    }

    if (bytes_read > 0) {
        unsigned int header_size = sizeof(Ethernet::Header);
        if (bytes_read > (int)header_size) {
            concrete_buf->set_payload_size(bytes_read - header_size);
        } else {
            concrete_buf->set_payload_size(0);
        }
    } else if (bytes_read < 0) {
        perror("[RawSocketEngine] Erro ao receber dados");
    }

    return bytes_read;
}

Engine::Address RawSocketEngine::get_self_mac_address() {
    char interface_name[] = "eth0";

    char path[256];
    snprintf(path, sizeof(path), "/sys/class/net/%s/address", interface_name);

    FILE* f = fopen(path, "r");
    if (!f) {
        perror("[RawSocketEngine] NIC Error: Nao foi possivel abrir o arquivo de MAC address");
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
        std::cout << "[RawSocketEngine] get_self_mac_address: MAC address read successfully." << std::endl;
    } else {
        fclose(f);
        throw std::runtime_error("Falha ao ler o endereço MAC do arquivo.");
    }

    fclose(f);
    return self_address;
}
