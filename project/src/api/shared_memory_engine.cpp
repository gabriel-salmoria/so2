#include "api/shared_memory_engine.hpp"
#include "helpers/shm_buffer.hpp"
#include "helpers/packets.hpp"
#include <stdexcept>
#include <sys/shm.h>
#include <iostream>
#include <fstream> // Required for std::ofstream
#include <thread>       // Required for std::this_thread::sleep_for
#include <chrono>       // Required for std::chrono::milliseconds
#include <sys/stat.h>   // Required for stat (para checar se o arquivo existe)
#include <cstdio>       // Required for std::remove




// temporario, precisamos ter a definicao de header aqui
struct Header {
    Port source_port;
    Port dest_port;
} __attribute__((packed));


/**
 * @brief Checa de forma simples se um arquivo existe.
 * Usado para a barreira de inicialização.
 */
bool file_exists(const char* path) {
    struct stat buffer;
    return (stat(path, &buffer) == 0);
}


// O construtor é agora muito simples, pois o Component genérico já fez o trabalho pesado.
SharedMemoryEngine::SharedMemoryEngine(bool is_gateway) : _shm_layout(nullptr), _my_port(0) {
    
    // Arquivo que o Gateway usa para criar a chave (ftok)
    const char* ftok_file = "/tmp/shmfile";
    
    // Arquivo que usaremos como BARREIRA DE INICIALIZAÇÃO
    const char* barrier_file = "/tmp/gateway_ready";

    // If this is the gateway, it is responsible for creating the ftok file.
    if (is_gateway) {
        std::ofstream(ftok_file).close();
        // Garante que a barreira de uma execução anterior seja limpa
        std::remove(barrier_file);
    }

    // 1. Get the key for the shared memory segment.
    key_t key = ftok(ftok_file, SHARED_MEMORY_KEY);
    if (key == -1) {
        throw std::runtime_error("SharedMemoryEngine: ftok failed to create a key.");
    }
    int shmid;
    if (is_gateway) {
        // I am the Gateway: I am responsible for CREATING the shared memory.
        shmid = shmget(key, sizeof(SharedMemoryLayout), IPC_CREAT | IPC_EXCL | 0666);
        if (shmid == -1) {
            throw std::runtime_error("SharedMemoryEngine: Gateway failed to create or get shared memory.");
        }
        void* temp_ptr = shmat(shmid, nullptr, 0);
        _shm_layout = static_cast<SharedMemoryLayout*>(temp_ptr);

        // As the creator, I must initialize the layout.
        new (_shm_layout) SharedMemoryLayout();
        _shm_layout->SetupMemory();

        _my_port = _shm_layout->sendRegistration(1);
        std::cout << "[SharedMemoryEngine] Gateway initialized shared memory and registered on port:" << (int)_my_port << std::endl;

        // --- SINALIZAR A BARREIRA ---
        // Crie o arquivo de barreira para sinalizar aos outros que estamos prontos.
        std::ofstream(barrier_file).close();
        std::cout << "[SharedMemoryEngine] Gateway criou a barreira." << std::endl;


    } else {
        // I am a regular component: I just need to get the existing memory.
        
        // --- ESPERAR NA BARREIRA ---
        // Não continue até que o Gateway tenha criado o arquivo de sinalização.
        int attempts = 500; // Espera máxima de 5 segundos (500 * 10ms)
        while (!file_exists(barrier_file) && attempts > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            attempts--;
        }

        if (attempts == 0) {
            throw std::runtime_error("SharedMemoryEngine: Component timed out waiting for Gateway barrier file.");
        }
        // --- FIM DA ESPERA ---

        shmid = shmget(key, 0, 0);

        if (shmid == -1) {
            throw std::runtime_error("SharedMemoryEngine: Component failed to get shared memory. Is the Gateway running?");
        }

         void* temp_ptr = shmat(shmid, nullptr, 0);
        _shm_layout = static_cast<SharedMemoryLayout*>(temp_ptr);
        _my_port = _shm_layout->sendRegistration();
    }

    if (_shm_layout == (void*)-1) {
       throw std::runtime_error("SharedMemoryEngine: shmat failed to attach to shared memory.");
    }
}

SharedMemoryEngine::~SharedMemoryEngine() {
    if (_shm_layout) {
        // Enviar uma mensagem de cancelamento de registo seria uma boa prática.
        _shm_layout->sendUnregistration(_my_port);
        shmdt(_shm_layout);
    }
}
Port SharedMemoryEngine::getPort() const {
    return _my_port;
}

Engine::Buffer SharedMemoryEngine::alloc(Address dst, Protocol_Number prot, unsigned int payload_size) {
    // Esta função aloca um buffer do pool partilhado.
    // 'dst' e 'prot' são ignorados, pois o roteamento é feito pelo Gateway.

    // 1. Usa a função getBuffer() do shm_layout para obter um índice de buffer livre.
    BufferPos buffer_index = _shm_layout->getBuffer();

    // 2. Obtém um ponteiro para o DataBuffer real.
    DataBuffer* data_buffer_ptr = &_shm_layout->buffer_pool[buffer_index];

    // Preenche a porta de origem no buffer, para que o Gateway saiba quem enviou.
    data_buffer_ptr->port = _my_port;
    data_buffer_ptr->data_type = _type;
    auto wrapper = new ShmBufferWrapper(data_buffer_ptr);
    wrapper->set_payload_size(payload_size);

    // 3. Cria e retorna o wrapper que implementa a interface AbstractBuffer.
    return wrapper;
}

void SharedMemoryEngine::free(Buffer buf) {
    if (!buf) return;
    ShmBufferWrapper* concrete_buf = static_cast<ShmBufferWrapper*>(buf);
    DataBuffer* data_buffer_ptr = concrete_buf->get_underlying_buffer();

    if (data_buffer_ptr) { // Só faz algo se o buffer apontar para memória partilhada
        // Calcula o índice do buffer.
        BufferPos buffer_index = data_buffer_ptr - _shm_layout->buffer_pool;
        // Chama a função do layout que decrementa o ref_count e liberta se necessário.
        _shm_layout->releaseBuffer(buffer_index);
    }

    // Apaga o objeto C++ do wrapper.
    delete concrete_buf;
}

int SharedMemoryEngine::send(Buffer buf) {
    if (!buf) return -1;

    // 1. Converte a interface de volta para o tipo concreto para aceder ao DataBuffer.
    ShmBufferWrapper* concrete_buf = static_cast<ShmBufferWrapper*>(buf);
    DataBuffer* data_buffer_ptr = concrete_buf->get_underlying_buffer();

    // 2. Calcula o índice do buffer a partir do seu ponteiro.
    BufferPos buffer_index = data_buffer_ptr - _shm_layout->buffer_pool;

    // possivelmente seja buffer_ptr+1 e dps header+1, algo assim.
    MessagePacket* msg = reinterpret_cast<MessagePacket*>(data_buffer_ptr->payload+sizeof(Header)+2);

    // send to gateway
    if (msg->receiver_mac[0] != 0 || msg->receiver_mac[1] != 0){
        Port gateway_port = 1;
        _shm_layout->send_to(buffer_index, gateway_port);
    }

    // send to specific port
    else if(msg->receiver_port){
        _shm_layout->send_to(buffer_index, msg->receiver_port);
    }

    // publish to all interested
    else {
        _shm_layout->sendMessage(buffer_index, msg->data_type);
    }

    // Retorna o tamanho do payload, mantendo a interface consistente.
    return buf->get_payload_size();
}
int SharedMemoryEngine::receive(Buffer buf) {
    if (!buf) {
        return -1;
    }

    // 1. Converte o "envelope" que a NIC nos deu para o nosso tipo concreto.
    ShmBufferWrapper* envelope_buf = static_cast<ShmBufferWrapper*>(buf);

    // 2. Espera na nossa mailbox privada por uma notificação do Gateway.
    // A função getMessage() já implementa a lógica de semáforos correta.
    ConsumerMailbox& my_mailbox = _shm_layout->mailboxes[_my_port];
    BufferPos received_buffer_index = my_mailbox.getMessage();

    // 3. Obtém o ponteiro para o DataBuffer real que o Gateway nos encaminhou.
    DataBuffer* received_data_ptr = &_shm_layout->buffer_pool[received_buffer_index];

    // 4. "Preenche" o envelope, fazendo-o apontar para os dados reais.
    // Isto é o coração do "no-copy" dentro da pilha de protocolos.
    envelope_buf->init(received_data_ptr);

    // Para consistência, precisamos de saber o tamanho do payload.
    // Vamos assumir que este tamanho está guardado no DataBuffer.
    // Se não estiver, teríamos de o adicionar à struct DataBuffer.
    // Por agora, vamos assumir que o payload ocupa o espaço todo.
    unsigned int message_size = Traits<RT_CSVP>::MTU; // Provisório
    envelope_buf->set_payload_size(message_size);

    // 5. Retorna o tamanho da mensagem útil para a NIC.
    return message_size;
}

bool SharedMemoryEngine::subscribe(commandType com, DataType dataType){
    if (com == COMMAND_SUBSCRIBE)
        this->_shm_layout->sendSubscribe(_my_port, dataType);

    else if (com == COMMAND_UNSUBSCRIBE)
        this->_shm_layout->sendUnsubscribe(_my_port, dataType);

    return true;
}