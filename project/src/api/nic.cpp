#include "api/nic.hpp"
#include <iostream>
#include "helpers/shm_buffer.hpp"
#include "helpers/ethernet_buffer.hpp"
#include "api/shared_memory_engine.hpp"
#include "api/raw_socket_engine.hpp"
#include "helpers/packets.hpp"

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
                
                // Aloca um NOVO buffer para a cópia
                Buffer sptp_copy = _engine->alloc(Address(), 0, buf->get_payload_size()); 
                
                if (sptp_copy) {
                    // Copia os metadados do buffer original para a cópia
                    sptp_copy->set_source_mac(buf->get_source_mac());
                    sptp_copy->set_timestamp(buf->get_timestamp());
                    sptp_copy->set_ether_type(buf->get_ether_type());
                    sptp_copy->set_payload_size(buf->get_payload_size());

                    // Copia o payload (Esta é uma operação custosa, mas necessária)
                    memcpy(sptp_copy->get_payload_ptr(), buf->get_payload_ptr(), buf->get_payload_size());

                    // Envia a CÓPIA para o canal SPTP (0x88B5)
                    // O SPTP agora é "dono" do buffer 'sptp_copy'.
                    Observed::notify(Ethernet::SPTP, sptp_copy); 
                }
            }

            // 5. O PASSO CHAVE: Notifica todos os observers (Protocolos) inscritos para este protocolo.
            // Isso chama o método update() da camada de Protocolo.
            bool delivered = Observed::notify(proto, buf);

            // Se nenhum observer estava escutando, nós devemos liberar o buffer.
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
    /*
    // Pega um buffer vazio, já informando o destino e o protocolo
    Buffer buf = this->alloc(dest, prot, size);
        if (!buf) {
        std::cerr << "NIC Error: Falha ao alocar buffer para envio." << std::endl;
        return -1;
    }
    memcpy(buf->get_payload_ptr(), data, size);
    buf->set_payload_size(size);

    return this->send(buf);
    */  return -1; // Placeholder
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
