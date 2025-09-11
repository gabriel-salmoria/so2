#pragma once

#include <atomic>
#include <cstdint>
#include <pthread.h> // For the mutex shared between processes
#include <semaphore.h> // For the semaphores shared between processes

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


// --- Shared Memory Structures ---

/**
 * @brief Represents a single data buffer in the "warehouse".
 * Contains the actual message payload and its control information.
 */
struct DataBuffer {
    // Atomic reference counter. It is decremented by each consumer.
    // The last one to decrement (to zero) frees this buffer.
    std::atomic<int32_t> ref_count;

    // The ID of the component that originated the message (for replies).
    uint8_t port;

    // type of the data written (smart data stuff).
    uint8_t data_type;

    // The message payload. The message is written here ONLY ONCE.
    unsigned char payload[Traits<RT_CSVP>::MTU];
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
    uint32_t head;

    // `tail`: Where the Consumer reads the next index. Modified only by the Consumer.
    uint32_t tail;

    // The queue itself, which contains the indices to the buffer_pool.
    uint32_t buffer_indices[MAILBOX_CAPACITY];
};


/**
 * @brief Gateway Request definition. It is used by components to notify the gateway of requests.
 * Each request contains a message type and a buffer index (will be negative if not necessary)
 */
struct GatewayRequest {
    uint8_t message_type;
    uint32_t buffer_index;
};


/**
 * @brief Gateway's mailbox structure.  It holds requests from components.
 * Each request is a GatewayRequest struct :
 */
struct GatewayMailbox {
    // Semaphore to notify the gateway that there are requests
    // Gateway sleeps here if there are no requests
    sem_t request_receiver;

    // Semaphore for flow control.
    // Components sleep here to send messages.
    sem_t request_sender;

    volatile uint32_t head;
    volatile uint32_t tail;

    GatewayRequest buffer_indices[MAILBOX_CAPACITY];
};

/**
 * @brief The complete structure representing the entire shared memory segment.
 */
struct SharedMemoryLayout {

    // Barrier for components to wait for the gateway to initialize the shared memory.
    sem_t init_barrier;

    // Barrier for components to register, before getting a port and starting normal operation.
    sem_t registration_barrier;

    // Gateway's mailbox, to receive requests from components.
    GatewayMailbox gateway_mailbox;

    // The buffer pool where the message data actually lives.
    DataBuffer buffer_pool[SHM_BUFFER_POOL_SIZE];


    // A mutex to protect access to the free buffer list.
    // Needs to be initialized as shared between processes.
    pthread_mutex_t free_list_mutex;

    // A simple circular queue for the indices of the free buffers.
    volatile uint32_t free_list_head;
    volatile uint32_t free_list_tail;
    uint32_t free_list_indices[SHM_BUFFER_POOL_SIZE];

    // An array of mailboxes, one for each potential component in the system.
    ConsumerMailbox mailboxes[MAX_COMPONENTS];
};
