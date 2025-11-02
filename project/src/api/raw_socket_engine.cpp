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
    socket_address.sll_protocol = htons(Ethernet::RT_CSVP);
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
         new (&_buffer_pool[i]) EthernetFrameBuffer();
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
int RawSocketEngine::receive(Buffer buf) {
    // A thread da NIC irá bloquear aqui, em vez de na chamada de sistema recvfrom.
    // O bloqueio é liberado pelo nosso signal handler via sem_post.
    sem_wait(&_sem_packet_received);

    EthernetFrameBuffer* concrete_buf = static_cast<EthernetFrameBuffer*>(buf);
    void* frame_ptr = concrete_buf->get_frame_ptr();
    unsigned int max_size = sizeof(Ethernet::Frame);
    int bytes_read = 0;

    // Loop para garantir que lemos um pacote que não foi enviado por nós mesmos.
    // Como o socket agora é assíncrono, a chamada recvfrom retorna imediatamente.
    while (true) {
        bytes_read = recvfrom(_socket_fd, frame_ptr, max_size, 0, NULL, NULL);

        if ((int)bytes_read <= 0) {
            // Se não havia nada para ler (ou ocorreu um erro), continuamos esperando pelo próximo sinal.
            // Para simplificar, podemos apenas retornar e deixar a NIC chamar receive novamente.
            return -1;
        }

        Ethernet::Frame* frame = static_cast<Ethernet::Frame*>(frame_ptr);

        // // --- LOG DE VERIFICAÇÃO (CORRIGIDO) ---
        // // Lemos o EtherType diretamente do membro "protocol"
        // unsigned short proto = ntohs(frame->protocol); 
        
        // std::cout << "[RawSocketEngine] PACOTE BRUTO RECEBIDO. "
        //           << "EtherType: 0x" << std::hex << proto << std::dec
        //           << ", Tamanho: " << bytes_read << " B, "
        //           // Acessa o "mac_source" diretamente
        //           << "MAC Origem: " << frame->mac_source.to_string() 
        //           << std::endl;
        // // --- FIM DO LOG ---

        // Se o pacote não for nosso, quebramos o loop para processá-lo.
        if (frame->mac_source != _mac_address) {
            break;
        }
        // Se for nosso, o loop continua e tentará ler o próximo pacote disponível.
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

// ... (O resto do arquivo .cpp, como alloc, free, send, get_self_mac_address, permanece inalterado)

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

    auto tp = std::chrono::system_clock::now();
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(tp.time_since_epoch());
    long long timestamp = us.count();
    concrete_buf->set_timestamp(timestamp);

    Ethernet::Address dest_mac = concrete_buf->get_destination_mac();

    memcpy(&dest_address.sll_addr, dest_mac.bytes, ETH_ALEN);

// // --- LOG DE CONFIRMAÇÃO ADICIONADO ---
//     unsigned short proto_no_buffer = concrete_buf->get_ether_type();
//     std::cout << "[RawSocketEngine] PRESTES A ENVIAR PACOTE. "
//               << "EtherType: 0x" << std::hex << proto_no_buffer << std::dec
//               << ", Tamanho: " << concrete_buf->get_frame_size() << " B."
//               << std::endl;
//     // --- FIM DO LOG ---

    int bytes_sent = sendto(_socket_fd, concrete_buf->get_frame_ptr(), concrete_buf->get_frame_size(), 0,
                            (struct sockaddr*)&dest_address, sizeof(dest_address));

    if (bytes_sent < 0) {
        perror("[RawSocketEngine] Erro ao enviar pacote");
        return -1;
    } else {
        return bytes_sent;
    }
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