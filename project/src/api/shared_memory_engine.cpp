#include "api/shared_memory_engine.hpp"
#include <iostream>

// A lógica de inicialização do socket agora é da RawSocketEngine
SharedMemoryEngine::SharedMemoryEngine() {

    // Inicializa o pool de buffers
    for (unsigned int i = 0; i < NUM_BUFFERS; ++i) {
        // Cria um obejto Buffer, no qual passa é armazenado no frame_memory(um bloco de memoria ja alocado)
        // o ponteiro daquele buffer é guardado no buffer_wrappers
        _buffer_wrappers[i] = Engine::Buffer(&_frame_memory[i], sizeof(Ethernet::Frame));
        // Fila de buffer livres
        _free_buffers.push(&_buffer_wrappers[i]);
    }
}

SharedMemoryEngine::~SharedMemoryEngine() {

}

int SharedMemoryEngine::send(const void* data, unsigned int size) {
    // necessario fazer alguma maneira de enviar o dado pra memoria compartilhada.
    // nic precisa conseguir acessar o layout de alguma maneira.

    int bytes_sent = 10;

    if (bytes_sent < 0) {
        perror("Error sending packet");
    }

    return bytes_sent;
}

int SharedMemoryEngine::receive(void* data, unsigned int size) {
    // necessario fazer alguma maneira de receber o dado da memoria compartilhada.
    // nic precisa conseguir acessar o layout de alguma maneira.

    int bytes_read = 10;

    if (bytes_read < 0) {
        perror("Error in receiving data");
        return -1;
    }

    return bytes_read;
}




// Aloca um buffer para receber/enviar mensagens
Engine::Buffer* SharedMemoryEngine::alloc(Address dst, Protocol_Number prot, unsigned int size){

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

        return buf;
    }
}

// Libera um buffer, devolvendo-o para o pool
void SharedMemoryEngine::free(Engine::Buffer* buf){
    if (!buf) return;
    {
        std::lock_guard<std::mutex> lock(_pool_mutex);
        _free_buffers.push(buf);
    }
}
