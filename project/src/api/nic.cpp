#include "api/nic.hpp"
#include <iostream>
#include "helpers/shm_buffer.hpp"
#include "helpers/ethernet_buffer.hpp"
#include "api/shared_memory_engine.hpp"
#include "api/raw_socket_engine.hpp"
#include "helpers/packets.hpp"
#include "helpers/timing_buffer.hpp"

const Ethernet::Address group_leader_mac = {{0x52, 0x54, 0x00, 0x12, 0x34, 0x00}};


// --- Construtor e Destrutor ---
NIC::NIC(Engine* engine)
    // A lista de inicialização de membros
    // Inicializa os membros da classe antes do corpo do construtor ser executado.
    :
      _receive_thread(),
      _running(true),
      _engine(engine)
{

    if (!engine) {
        throw std::invalid_argument("Engine cannot be null");
    }

    // Inicia a thread interna de recebimento que rodará em background.
    _receive_thread = std::thread(&NIC::receive_thread_loop, this);
}

NIC::~NIC() {
    _running = false; // Sinaliza para a thread terminar
     std::cout << "NIC: Destruindo NIC e esperando a thread de recebimento terminar..." << std::endl;
    if (_receive_thread.joinable()) {
        // Em um cenário real, seria necessário um mecanismo para desbloquear a chamada
        // do receive() da engine (ex: fechar o socket) para garantir que a thread termine.
        _receive_thread.join();
    }
}

void NIC::receive_thread_loop() {
    std::cout << "NIC: Thread de recebimento iniciada." << std::endl;
    while (_running) {
        // 1. Pega um buffer para o recebimento (buffer pode ser de qualquer tipo)
        Buffer buf = _engine->alloc(Address(), 0, 1500);
        // Caso não tenha buffer vazio, ela espera e tenta de novo
        if (!buf) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10)); // Pool vazio, aguarda um pouco
            continue;
        }

        // 2. Bloqueia e espera por um pacote da engine.
        int bytes_read = _engine->receive(buf);

        if (bytes_read > 0) {
            // 4. Inspeciona o frame para descobrir o número do protocolo
            Protocol_Number proto = buf->get_ether_type();

            if (_engine == dynamic_cast<RawSocketEngine*>(_engine)) {
                // Get the source MAC address
                Ethernet::Address mac = buf->get_source_mac();

                // Only sync with group leader
                if (mac == group_leader_mac) {
                    // Extract timestamp and create TimingBufferWrapper
                    long long ts = buf->get_timestamp();
                    AbstractBuffer* timing_buf = new TimingBufferWrapper(ts, mac);
                    // Notify SPTP with the fake buffer
                    Observed::notify(Ethernet::SPTP, timing_buf);     
                }            
            }

            // Enviamos o buffer original para os verdadeiros interessados
            bool delivered = false; 

            if (proto != Ethernet::SPTP) { // Garantimos que o SPTP não receba duas vezes
                delivered = Observed::notify(proto, buf);
            } 
            else {}

            // Se nenhum observer estava escutando ou o destino era o próprio SPTP, nós devemos liberar o buffer original.
            if (!delivered) {
                _engine->free(buf);
            }
        }
        else {
            // Se o receive falhou ou deu timeout, apenas devolve o buffer para o pool.
            _engine->free(buf);
        }
    }
    std::cout << "NIC: Thread de recebimento finalizada." << std::endl;
}

// --- Métodos de Envio ---

// METODO NAO IMPLEMENTADO
int NIC::send(Address dest, Protocol_Number prot, const void* data, unsigned int size) {
    return -1; // Placeholder
    }

// Envio efetivo de pacote ethernet com buffer (Interface de Alta Performance)
int NIC::send(Buffer buf) {
    if (!buf) return -1;

    // A Engine sabe como extrair os dados necessários do AbstractBuffer para enviar.
    int bytes_sent = _engine->send(buf);
    return bytes_sent;
}


// --- Métodos de Gerenciamento de Buffer ---

NIC::Buffer NIC::alloc(Address dst, Protocol_Number prot, unsigned int payload_size) {
   return _engine->alloc(dst, prot, payload_size);
}

// Recebe um buffer livre e adicione de volta a fila
void NIC::free(Buffer buf) {
    if (dynamic_cast<EthernetFrameBuffer*>(buf) && dynamic_cast<RawSocketEngine*>(_engine)) {
        _engine->free(buf);
    } else if (dynamic_cast<ShmBufferWrapper*>(buf) && dynamic_cast<SharedMemoryEngine*>(_engine)) {
        _engine->free(buf);
    }
}

Ethernet::Address NIC::address() const {
    // Tenta fazer o cast do nosso ponteiro de Engine genérico
    // para um ponteiro de RawSocketEngine.
    RawSocketEngine* raw_engine = dynamic_cast<RawSocketEngine*>(_engine);

    if (raw_engine) {
        // Sucesso! A engine é um RawSocketEngine.
        // Podemos chamar com segurança a função dele.
        return raw_engine->get_self_mac_address();
    }

    // Se o cast falhar (ex: a engine é uma SharedMemoryEngine),
    // retornamos um endereço MAC nulo (padrão).
    return Ethernet::Address();
}
