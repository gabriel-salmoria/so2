#pragma once

#include <atomic>
#include <cstdint>
#include <pthread.h> // For the mutex shared between processes
#include <semaphore.h> // For the semaphores shared between processes
#include <iostream>

#include "buffer.hpp"
#include "traits.hpp" // To access the MTU

// --- Configurable Constants ---

// The maximum number of components/processes that can exist in the system.
// This defines the number of "mailboxes".
constexpr int MAX_COMPONENTS = 32;

// The total number of data buffers in the shared "warehouse".
// This is the maximum number of "in-flight" messages in the system.
constexpr int SHM_BUFFER_POOL_SIZE = 256;

// The capacity of each individual mailbox (how many notifications it can hold).
constexpr int MAILBOX_CAPACITY = 64;


#define SHARED_MEMORY_KEY 0x1234


#define MESSAGE_TYPE_REGISTER           0
#define MESSAGE_TYPE_UNREGISTER         1

#define MESSAGE_TYPE_SUBSCRIBE          2
#define MESSAGE_TYPE_UNSUBSCRIBE        3

#define MESSAGE_TYPE_SEND               4

using Port = uint8_t;
using DataType = uint8_t;
using BufferPos = uint32_t;
using MessageType = uint8_t;



// --- Type Definitions ---
const DataType DATA_TYPE_ACCELERATION = 1;
const DataType DATA_TYPE_SPEED        = 2;


// --- Shared Memory Structures ---

/**
 * @brief Represents a single data buffer in the "warehouse".
 * Contains the actual message payload and its control information.
 */
struct DataBuffer {
    // Atomic reference counter. It is decremented by each consumer.
    // The last one to decrement (to zero) frees this buffer.
    std::atomic<int32_t> ref_count;

    // The physical port that this message should be sent to.
    // set to zero if not used (internal message).
    Port phys_port;

    // The ID of the component that originated the message (for replies).
    Port port;

    // type of the data written (smart data stuff).
    DataType data_type;

    // The message payload. The message is written here ONLY ONCE.
    unsigned char payload[Traits<RT_CSVP>::MTU];

    DataBuffer() = default;
};

/**
 * @brief Represents the individual "mailbox" of each component.
 * It is a circular queue that stores ONLY indices to the DataBuffers.
 */
struct ConsumerMailbox {
    // Semaphore to notify the consumer that there are new messages for them.
    // The consumer is blocked on `sem_wait()` on this semaphore.
    sem_t items_available;

    // Semaphore for flow control (back-pressure).
    // The Gateway is blocked here if the mailbox is full.
    sem_t slots_available;

    // `head`: Where the Gateway writes the next index. Modified only by the Gateway.
    BufferPos head;

    // `tail`: Where the Consumer reads the next index. Modified only by the Consumer.
    BufferPos tail;

    // The queue itself, which contains the indices to the buffer_pool.
    BufferPos buffer_indices[MAILBOX_CAPACITY];

    ConsumerMailbox() : head(0), tail(0) {
        sem_init(&items_available, 1, 0);
        sem_init(&slots_available, 1, MAILBOX_CAPACITY-1);
    }

    void sendMessage(BufferPos index) {
        sem_wait(&this->slots_available);
        this->buffer_indices[this->head] = index;
        this->head = (this->head + 1) % MAILBOX_CAPACITY;
        sem_post(&this->items_available);
    }

    BufferPos getMessage() {
        sem_wait(&this->items_available);
        BufferPos index = this->buffer_indices[this->tail];
        this->tail = (this->tail + 1) % MAILBOX_CAPACITY;
        sem_post(&this->slots_available);

        return index;
    }
};


/**
 * @brief Gateway Request definition. It is used by components to notify the gateway of requests.
 * Each request contains a message type and a buffer index (will be negative if not necessary)
 */
struct GatewayRequest {
    MessageType message_type;
    BufferPos buffer_index;
};


/**
 * @brief Gateway's mailbox structure.  It holds requests from components.
 * Each request is a GatewayRequest struct :
 */
struct GatewayMailbox {

    // Semaphore to notify the gateway that there are requests
    // Gateway sleeps here if there are no requests
    sem_t gateway_semaphore;

    // if there are no slots available, the component sleeps here.
    sem_t slots_available;

    // avoid racing conditions between a component and the gateway.
    pthread_mutex_t mailbox_mutex;

    BufferPos head;
    BufferPos tail;

    GatewayRequest buffer_indices[MAILBOX_CAPACITY];


    GatewayMailbox() : head(0), tail(0) {

        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
        pthread_mutex_init(&mailbox_mutex, &attr);
        pthread_mutexattr_destroy(&attr);

        sem_init(&gateway_semaphore, 1, 0);
        sem_init(&slots_available, 1, MAILBOX_CAPACITY-1);
    }

    void sendRequest(GatewayRequest req) {
        sem_wait(&this->slots_available);
        pthread_mutex_lock(&this->mailbox_mutex);
        std::cout << "Sending request at head: " << this->head << std::endl;
        this->buffer_indices[this->head] = req;
        this->head = (this->head + 1) % MAILBOX_CAPACITY;
        pthread_mutex_unlock(&this->mailbox_mutex);

        sem_post(&this->gateway_semaphore);
    }

    GatewayRequest getRequest() {
        pthread_mutex_lock(&this->mailbox_mutex);
        std::cout << "Getting request at tail: " << this->tail << std::endl;

        GatewayRequest req = this->buffer_indices[this->tail];
        this->tail = (this->tail + 1) % MAILBOX_CAPACITY;
        pthread_mutex_unlock(&this->mailbox_mutex);

        sem_post(&this->slots_available);

        return req;
    }
};

struct RegistrationSpace {
    // Barrier for components to register, before getting a port and starting normal operation.
    sem_t registration_barrier;

    // the place that the gateway writes after registrating a component
    Port registration_port;

    // gateway sleeps here until the component reads the port assigned to it.
    sem_t confirmation_barrier;

    RegistrationSpace() {
        sem_init(&this->registration_barrier, 1, 0);
        sem_init(&this->confirmation_barrier, 1, 0);
        this->registration_port = 0;
    };


};

/**
 * @brief The complete structure representing the entire shared memory segment.
 */
struct SharedMemoryLayout {

    RegistrationSpace registration_space;

    // Gateway's mailbox, to receive requests from components.
    GatewayMailbox gateway_mailbox;

    // The buffer pool where the message data actually lives.
    DataBuffer buffer_pool[SHM_BUFFER_POOL_SIZE];

    // Semaphore to count how many buffers are available in the pool.
    sem_t buffer_pool_slots;

    // A mutex to protect access to the free buffer list.
    // Needs to be initialized as shared between processes.
    pthread_mutex_t free_list_mutex;

    // A simple circular queue for the indices of the free buffers.
    BufferPos free_list_head;
    BufferPos free_list_tail;

    BufferPos free_list_indices[SHM_BUFFER_POOL_SIZE];

    // An array of mailboxes, one for each potential component in the system.
    ConsumerMailbox mailboxes[MAX_COMPONENTS];

    // initializer of the variables defined.
    void SetupMemory() {
        this->registration_space = RegistrationSpace();

        this->gateway_mailbox = GatewayMailbox();

        for (int i = 0; i < SHM_BUFFER_POOL_SIZE; i++) {
            new (&this->buffer_pool[i]) DataBuffer();
        }

        sem_init(&this->buffer_pool_slots, 1, SHM_BUFFER_POOL_SIZE);

        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED); // allows sharing across processes

        pthread_mutex_init(&this->free_list_mutex, &attr);
        pthread_mutexattr_destroy(&attr);


        this->free_list_head = 0;
        this->free_list_tail = 0;

        for (int i = 0; i < SHM_BUFFER_POOL_SIZE; i++) {
            this->free_list_indices[i] = i;
        }

        for (int i = 0; i < MAX_COMPONENTS; i++) {
            new (&this->mailboxes[i]) ConsumerMailbox();
        }
    }

    void answerRegistration(Port port) {
        this->registration_space.registration_port = port;

        sem_post(&this->registration_space.registration_barrier);
        sem_wait(&this->registration_space.confirmation_barrier);
    }

    // =========================================================
    // Control messages - Component side
    // =========================================================

    Port sendRegistration() {
        GatewayRequest req = {MESSAGE_TYPE_REGISTER, 0};

        this->gateway_mailbox.sendRequest(req);

        sem_wait(&this->registration_space.registration_barrier);
        Port assigned_port = this->registration_space.registration_port;
        sem_post(&this->registration_space.confirmation_barrier);

        return assigned_port;
    }

    void sendUnregistration(Port component_port) {
        BufferPos buffer_index = this->getBuffer();

        this->buffer_pool[buffer_index].ref_count.store(1);
        this->buffer_pool[buffer_index].phys_port = 0;
        this->buffer_pool[buffer_index].port = component_port;
        this->buffer_pool[buffer_index].data_type = 0;

        GatewayRequest req = {MESSAGE_TYPE_UNREGISTER, buffer_index};

        this->gateway_mailbox.sendRequest(req);
    }

    void sendSubscribe(Port component_port, DataType data_type) {
        BufferPos buffer_index = this->getBuffer();

        this->buffer_pool[buffer_index].ref_count.store(1);
        this->buffer_pool[buffer_index].phys_port = 0;
        this->buffer_pool[buffer_index].port = component_port;
        this->buffer_pool[buffer_index].data_type = data_type;

        GatewayRequest req = {MESSAGE_TYPE_SUBSCRIBE, buffer_index};

        this->gateway_mailbox.sendRequest(req);
    }

    void sendUnsubscribe(Port component_port, DataType data_type) {
        BufferPos buffer_index = this->getBuffer();

        this->buffer_pool[buffer_index].ref_count.store(1);
        this->buffer_pool[buffer_index].phys_port = 0;
        this->buffer_pool[buffer_index].port = component_port;
        this->buffer_pool[buffer_index].data_type = data_type;

        GatewayRequest req = {MESSAGE_TYPE_UNSUBSCRIBE, buffer_index};

        this->gateway_mailbox.sendRequest(req);
    }


    // =========================================================
    // Message manipulation - Component side
    // =========================================================

    BufferPos getBuffer() {
        sem_wait(&this->buffer_pool_slots);

        pthread_mutex_lock(&this->free_list_mutex);
        uint32_t index = this->free_list_indices[this->free_list_tail];
        this->free_list_tail = (this->free_list_tail + 1) % SHM_BUFFER_POOL_SIZE;
        pthread_mutex_unlock(&this->free_list_mutex);

        return index;
    }

    // Apenas lê o conteúdo de um buffer, sem o libertar.
    void readBuffer(DataBuffer& destination, BufferPos source_pos) {
        // Copia os metadados e o payload.
        destination.phys_port    = this->buffer_pool[source_pos].phys_port;
        destination.port         = this->buffer_pool[source_pos].port;
        destination.data_type    = this->buffer_pool[source_pos].data_type;
        // Usa std::memcpy para a cópia eficiente do payload.
        std::memcpy(destination.payload, this->buffer_pool[source_pos].payload, sizeof(destination.payload));
    }

    // Liberta um buffer, decrementando o ref_count.
    // Se for o último, devolve o buffer ao pool de livres.
    void releaseBuffer(BufferPos pos) {
        // Decrementa e, se o valor anterior era 1 (agora é 0), liberta o buffer.
        if (this->buffer_pool[pos].ref_count.fetch_sub(1) == 1) {
            pthread_mutex_lock(&this->free_list_mutex);

            this->free_list_indices[this->free_list_head] = pos;
            this->free_list_head = (this->free_list_head + 1) % SHM_BUFFER_POOL_SIZE;

            pthread_mutex_unlock(&this->free_list_mutex);
            sem_post(&this->buffer_pool_slots);
        }
    }

    void sendMessage(BufferPos buffer_index) {
        GatewayRequest req = {MESSAGE_TYPE_SEND, buffer_index};

        this->gateway_mailbox.sendRequest(req);
    }
};
