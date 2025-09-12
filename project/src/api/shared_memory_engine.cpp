#include "api/shared_memory_engine.hpp"
#include "api/shm_layout.hpp"


#include <sys/ipc.h>
#include <iostream>
#include <sys/shm.h>
#include <thread>
#include <unistd.h> // Para getpid()




// A lógica de inicialização do socket agora é da RawSocketEngine
SharedMemoryEngine::SharedMemoryEngine() {
    key_t key = ftok("shmfile", SHARED_MEMORY_KEY);
    int shmid = shmget(key, sizeof(SharedMemoryLayout), 0666 | IPC_CREAT);
    if (shmid < 0) {
        perror("shmget");
    }

    this->shm_layout = (SharedMemoryLayout*) shmat(shmid, nullptr, 0);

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
    if (this->shm_layout) {
        shmdt(this->shm_layout);
    }
}

int SharedMemoryEngine::send(const void* data, unsigned int size) {

    std::cout << "Engine send, port: " << (int)_port << std::endl;

    if (!_port || (0 <= _port and _port <= 100)) {
        return sizeof(uint32_t);
    }

    if (size != sizeof(uint32_t)) {
        return -1;
    }
    BufferPos buffer_pos = this->shm_layout->getBuffer();
    DataBuffer& buffer = this->shm_layout->buffer_pool[buffer_pos];

    memcpy(&buffer, data, size);

    this->shm_layout->sendMessage(buffer_pos);


    return sizeof(uint32_t);
}

int SharedMemoryEngine::receive(void* data, unsigned int size) {
    std::cout << "Engine receive, port: " << (int)_port << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    if (!_port || (0 <= _port and _port <= 100)) {
        return sizeof(uint32_t);
    }
    ConsumerMailbox& my_mailbox = this->shm_layout->mailboxes[_port];
    std::cout << _port << std::endl;
    BufferPos pos = my_mailbox.getMessage();

    this->shm_layout->readBuffer(*(DataBuffer*)data, pos);

    int bytes_read = 10;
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
