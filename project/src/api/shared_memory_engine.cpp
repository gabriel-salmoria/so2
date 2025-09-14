// Salve como: project/src/api/shared_memory_engine.cpp

#include "api/shared_memory_engine.hpp"
#include "api/shm_buffer.hpp"
#include <stdexcept>
#include <sys/shm.h>
#include <iostream>


// O construtor é agora muito simples, pois o Component genérico já fez o trabalho pesado.
SharedMemoryEngine::SharedMemoryEngine() : _shm_layout(nullptr), _my_port(0) {
    // 1. Obtém a chave e liga-se à memória partilhada.
    // O Component já fez shmget/shmat, então só precisamos de obter o ponteiro.
    // Esta parte é um pouco redundante se o Component já o faz,
    // mas vamos mantê-la para que a Engine seja autónoma.
    key_t key = ftok("shmfile", SHARED_MEMORY_KEY);
    if (key == -1) {
        throw std::runtime_error("SharedMemoryEngine: Falha ao gerar chave com ftok().");
    }
    int shmid = shmget(key, 0, 0); // Obtém o ID sem criar
    if (shmid == -1) {
        throw std::runtime_error("SharedMemoryEngine: Falha ao obter shmid. O Gateway está a correr?");
    }
    void* temp_ptr = shmat(shmid, nullptr, 0);
    if (temp_ptr == (void*)-1) {
        throw std::runtime_error("SharedMemoryEngine: Falha ao mapear a memória com shmat().");
    }
    _shm_layout = static_cast<SharedMemoryLayout*>(temp_ptr);

    // 2. Regista-se no Gateway usando a função do shm_layout para obter um port.
    _my_port = _shm_layout->sendRegistration();

    std::cout << "[DEBUG] Engine registrada no Gateway com a porta: " << (int)_my_port << std::endl;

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

    // 3. Usa a função sendMessage() do shm_layout para notificar o Gateway.
    _shm_layout->sendMessage(buffer_index);

    // Retorna o tamanho do payload, mantendo a interface consistente.
    return buf->get_payload_size();
}
int SharedMemoryEngine::receive(Buffer buf) {
    if (!buf) {
        std::cout << "[DEBUG] SharedMemoryEngine::receive: Buffer is null, returning -1." << std::endl;
        return -1;
    }

    // 1. Converte o "envelope" que a NIC nos deu para o nosso tipo concreto.
    ShmBufferWrapper* envelope_buf = static_cast<ShmBufferWrapper*>(buf);

    std::cout << "[DEBUG] SharedMemoryEngine::receive: Waiting for message on port " << (int)_my_port << std::endl;

    // 2. Espera na nossa mailbox privada por uma notificação do Gateway.
    // A função getMessage() já implementa a lógica de semáforos correta.
    ConsumerMailbox& my_mailbox = _shm_layout->mailboxes[_my_port];
    BufferPos received_buffer_index = my_mailbox.getMessage();

    std::cout << "[DEBUG] SharedMemoryEngine::receive: Received buffer index " << received_buffer_index << std::endl;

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

    std::cout << "[DEBUG] SharedMemoryEngine::receive: Envelope initialized, payload size set to " << message_size << std::endl;

    // 5. Retorna o tamanho da mensagem útil para a NIC.
    return message_size;
}

void SharedMemoryEngine::subscribe(DataType dataType){
    this->_shm_layout->sendSubscribe(_my_port, dataType);
}

void SharedMemoryEngine::unsubscribe(DataType dataType){
    this->_shm_layout->sendUnsubscribe(_my_port, dataType);
}
