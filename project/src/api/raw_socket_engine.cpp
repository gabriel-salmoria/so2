// Salve como: project/src/api/raw_socket_engine.cpp

#include <stdexcept>
#include <iostream>
#include <iomanip>
#include <cstring>
#include <csignal>
#include <fcntl.h>
#include <semaphore.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <chrono>

#include "api/raw_socket_engine.hpp"
#include "helpers/packets.hpp"

void print_packet(MessagePacket* packet){
    if (!packet) {
        std::cout << "Packet: nullptr" << std::endl;
        return;
    }

    std::cout << "MessagePacket {" << std::endl;
    std::cout << "  new_flag: " << (packet->new_flag ? "true" : "false") << std::endl;

    std::cout << "  sender_mac: ";
    for (int i = 0; i < 6; ++i) {
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<int>(packet->sender_mac[i]);
        if (i < 5) std::cout << ":";
    }
    std::cout << std::dec << std::endl;

    std::cout << "  sender_port: " << static_cast<int>(packet->sender_port) << std::endl;

    std::cout << "  receiver_mac: ";
    for (int i = 0; i < 6; ++i) {
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<int>(packet->receiver_mac[i]);
        if (i < 5) std::cout << ":";
    }
    std::cout << std::dec << std::endl;

    std::cout << "  receiver_port: " << static_cast<int>(packet->receiver_port) << std::endl;

    std::cout << "  data_type: " << static_cast<int>(packet->data_type) << std::endl;

    // Print Data union (try to print both float and int representations)
    std::cout << "  data: { f: " << packet->data.f << ", i: " << packet->data.i << ", bytes: ";
    for (int i = 0; i < 4; ++i) {
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<int>(packet->data.bytes[i]);
        if (i < 3) std::cout << " ";
    }
    std::cout << std::dec << " }" << std::endl;

    std::cout << "  timestamp: " << packet->timestamp << std::endl;
    std::cout << "  protocol: 0x" << std::hex << std::setw(4) << packet->protocol << std::endl;

    std::cout << "}" << std::endl;
}



// --- Inicialização do ponteiro estático ---
RawSocketEngine* RawSocketEngine::_instance_for_handler = nullptr;


// --- Implementação do Signal Handler ---
// Esta função é chamada pelo SO quando um pacote chega no socket (devido ao SIGIO)
void RawSocketEngine::packet_arrival_handler(int signum) {
    if (_instance_for_handler) {
        // 'sem_post' incrementa o semáforo, liberando a thread que espera em 'sem_wait' no método receive()
        sem_post(&_instance_for_handler->_sem_packet_received);
    }
}


RawSocketEngine::RawSocketEngine() {
    // 1. Inicia o socket raw
    _socket_fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (_socket_fd < 0) {
        perror("Error in socket initialization");
        throw std::runtime_error("Failed to initialize raw socket.");
    }

    // --- Configuração para SIGIO (Propagação Imediata) ---
    _instance_for_handler = this; // Aponta a variável estática para esta instância
    sem_init(&_sem_packet_received, 0, 0); // Inicializa o semáforo com 0
    signal(SIGIO, packet_arrival_handler); // Registra o handler para o sinal SIGIO
    fcntl(_socket_fd, F_SETOWN, getpid()); // Define este processo como o "dono" do socket para receber o sinal
    int flags = fcntl(_socket_fd, F_GETFL);
    fcntl(_socket_fd, F_SETFL, flags | O_ASYNC); // Habilita o modo I/O assíncrono no socket
    // --------------------------------------------------------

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

    // Printa o mac
    std::cout << "[RawSocketEngine] Initialized on interface 'eth0' with MAC: "
              << _mac_address.to_string() << std::endl;

    for (unsigned int i = 0; i < NUM_BUFFERS; i++){
         new (&_buffer_pool[i]) MessagePacket();
    }

    _pool_head = 0;
    _pool_tail = 0;
}

RawSocketEngine::~RawSocketEngine() {
    sem_destroy(&_sem_packet_received); // Libera os recursos do semáforo
    if (_socket_fd >= 0) {
        close(_socket_fd);
    }
}

// O método receive agora espera pelo sinal em vez de bloquear no recvfrom
int RawSocketEngine::receive(MessagePacket* packet) {

    sem_wait(&_sem_packet_received);

    unsigned int max_size = sizeof(MessagePacket);
    int bytes_read = 0;

    // Loop para garantir que lemos um pacote que não foi enviado por nós mesmos.
    // Como o socket agora é assíncrono, a chamada recvfrom retorna imediatamente.
    while (true) {
        bytes_read = recvfrom(_socket_fd, packet, max_size, 0, NULL, NULL);

        if (bytes_read <= 0) continue;

        if (packet->protocol != Ethernet::PTP and packet->protocol != Ethernet::RT_CSVP){
            std::cout << "Dropping random packet." << std::endl;
            continue;
        }

        std::cout << "[RawSocketEngine] Pacote recebido:" << std::endl;
        print_packet(packet);


        bool is_broadcast = true;
        bool for_me = true;
        for (int i = 0; i < 6; i++){
            if (packet->receiver_mac[i] != 0xFF){
                is_broadcast = false;
            }
            if (packet->receiver_mac[i] != _mac_address.bytes[i]){
                for_me = false;
            }
        }

        if (for_me or is_broadcast) {
            break;
        }

    }

    return bytes_read;
}


MessagePacket* RawSocketEngine::alloc(Engine::Address dst, Engine::Protocol_Number prot, unsigned int size) {
    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        // Verifica se há buffer disponivel (cabeca e cauda na mesma posicao)
        if (_pool_tail == _pool_head and _pool_count.load() == NUM_BUFFERS) {
            return nullptr;
        }

        // Pega o buffer da posição da cauda.
        MessagePacket* buf = &_buffer_pool[_pool_tail];
        // Avança a cauda, dando a volta no final do array.
        _pool_tail = (_pool_tail + 1) % NUM_BUFFERS;
        _pool_count.fetch_add(1);

        return buf;
    }
}

void RawSocketEngine::free(MessagePacket* packet) {
    if (!packet) {
        return;
    }
    std::cout << "RSEngine: Free called." << std::endl;

    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        unsigned int next_head = (_pool_head + 1) % NUM_BUFFERS;
        if (next_head == _pool_tail and _pool_count.load() == 0) {
            return;
        }

        // Avança a cabeça, dando a volta no final do array.
        _pool_head = next_head;
        _pool_count.fetch_sub(1);
    }
}


int RawSocketEngine::send(MessagePacket* packet) {
    struct sockaddr_ll dest_address;

    dest_address.sll_ifindex = _interface_index;
    dest_address.sll_protocol = htons(packet->protocol);
    dest_address.sll_halen = ETH_ALEN;

    memcpy(dest_address.sll_addr, packet->receiver_mac, ETH_ALEN);


    int bytes_sent = sendto(
        _socket_fd,
        packet,
        sizeof(MessagePacket),
        0,
        (struct sockaddr*)&dest_address,
        sizeof(dest_address)
    );

    if (bytes_sent < 0) {
        perror("[RawSocketEngine] Erro ao enviar pacote");
        return -1;
    }


    return bytes_sent;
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
