#pragma once

#include <atomic>
#include <cstdint>
#include <pthread.h> // For the mutex shared between processes
#include <semaphore.h> // For the semaphores shared between processes
#include <iostream>
#include <unistd.h>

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

// Static amount of data types that exist -> will progress to accord to smartdata
constexpr int MAX_DATA_TYPES = 32;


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
    sem_t messages_available;

    // `head`: Where the Gateway writes the next index. Modified only by the Gateway.
    BufferPos head;

    // `tail`: Where the Consumer reads the next index. Modified only by the Consumer.
    BufferPos tail;

    // The queue itself, which contains the indices to the buffer_pool.
    BufferPos buffer_indices[MAILBOX_CAPACITY];

    ConsumerMailbox() : head(0), tail(0) {
        sem_init(&messages_available, 1, 0);
    }

    void sendMessage(BufferPos index) {
        this->buffer_indices[this->head] = index;
        this->head = (this->head + 1) % MAILBOX_CAPACITY;
        sem_post(&this->messages_available);
    }

    BufferPos getMessage() {
        sem_wait(&this->messages_available);
        BufferPos index = this->buffer_indices[this->tail];
        this->tail = (this->tail + 1) % MAILBOX_CAPACITY;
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
        this->buffer_indices[this->head] = req;
        this->head = (this->head + 1) % MAILBOX_CAPACITY;
        pthread_mutex_unlock(&this->mailbox_mutex);

        sem_post(&this->gateway_semaphore);
    }

    GatewayRequest getRequest() {
        pthread_mutex_lock(&this->mailbox_mutex);

        GatewayRequest req = this->buffer_indices[this->tail];
        this->tail = (this->tail + 1) % MAILBOX_CAPACITY;
        pthread_mutex_unlock(&this->mailbox_mutex);

        sem_post(&this->slots_available);

        return req;
    }
};

struct RegistrationSpace {
    // Global lock for Registration
    pthread_mutex_t registration_space_mutex;

    // Vector for holding all mapped components where index is PORT and content is PID
    bool ports_map[MAX_COMPONENTS+1]; // The +1 is because of indexes starting in 1 (gateway)

    RegistrationSpace() {
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
        pthread_mutex_init(&registration_space_mutex, &attr);
        pthread_mutexattr_destroy(&attr);

        ports_map[0] = true; // Port 0 is invalid, so we mark it as taken.
        for (int i = 1; i < MAX_COMPONENTS+1; i++){
            ports_map[i] = false;
        }

    };
};

struct SubscriptionSpace {
    // Vector for holding all current consumers of all datatypes
    Port consumers[MAX_DATA_TYPES][MAX_COMPONENTS]; // The consumers mapping structure

    // --- Readers-Writers Sync Primitives (per data type) ---
    // Mutex to protect the read_count and write_count for each data type
    pthread_mutex_t reader_mutex[MAX_DATA_TYPES];
    pthread_mutex_t writer_mutex[MAX_DATA_TYPES];

    // Semaphore that writers lock to prevent new readers from entering.
    sem_t read_try[MAX_DATA_TYPES];

    // Semaphore that ensures exclusive access to the resource (the consumers array).
    // Locked by the first reader and by every writer.
    sem_t resource_access[MAX_DATA_TYPES];

    // Number of active readers for each data type
    int read_count[MAX_DATA_TYPES];

    // Number of waiting/active writers for each data type
    int write_count[MAX_DATA_TYPES];

    SubscriptionSpace() {
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);

        for (int i = 0; i < MAX_DATA_TYPES; i++) {
            // Initialize counters
            read_count[i] = 0;
            write_count[i] = 0;

            // Initialize mutexes
            pthread_mutex_init(&reader_mutex[i], &attr);
            pthread_mutex_init(&writer_mutex[i], &attr);

            // Initialize semaphores (shared between processes, initial value 1)
            sem_init(&read_try[i], 1, 1);
            sem_init(&resource_access[i], 1, 1);
        }
        pthread_mutexattr_destroy(&attr);
    }
};

/**
 * @brief The complete structure representing the entire shared memory segment.
 */
struct SharedMemoryLayout {

    RegistrationSpace registration_space;

    SubscriptionSpace subscription_space;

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

        // Instantiates and clears all subscribers for startup
        this->subscription_space = SubscriptionSpace();
        for (auto i = 0 ; i < MAX_DATA_TYPES ; i++){
            for (auto j = 0 ; j < MAX_COMPONENTS ; j++){
                this->subscription_space.consumers[i][j] = 0;
            }
        }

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

    // =========================================================
    // Control messages - Component side
    // =========================================================

    /**
     *
     * @brief Looks for first unallocated port and gets it (accepts specific port get for gateway).
     *
     * [TEMP] We should change the name to Register() or GetPort().
     *
     * @return The allocated Port for the component or 0 for error.
     */
     Port sendRegistration(Port requested_port = 0) {
         std::cout << "[SharedMemoryLayout] sendRegistration called for port " << (int)requested_port << std::endl;
         pthread_mutex_lock(&this->registration_space.registration_space_mutex);

         // Case 1: Gateway is requesting its static port.
         if ((int)requested_port == 1) {
             if (this->registration_space.ports_map[1] == 0) {
                 this->registration_space.ports_map[1] = 1;
                 pthread_mutex_unlock(&this->registration_space.registration_space_mutex);
                 return 1;
             } else {
                 // This is a critical configuration error if another component took port 1.
                 pthread_mutex_unlock(&this->registration_space.registration_space_mutex);
                 return 0; // Return error
             }
         }

         // Case 2: A regular component is requesting a dynamic port.
         Port assigned_port = 2;
         for (Port i = 2; i < MAX_COMPONENTS; i++) { // Start looking from port 2
             if (this->registration_space.ports_map[i] == 0) {
                 this->registration_space.ports_map[i] = 1;
                 assigned_port = i;
                 break;
             }
         }

         pthread_mutex_unlock(&this->registration_space.registration_space_mutex);
         return assigned_port;
     }

     /**
     *
     * @brief Unsubscribe from all data types and unregister port.
     *
     * [TEMP] We should change the name to UnRegister() or ReleasePort().
     * [TEMP] WE HAVE TO UNSUB FROM ALL THE DATATYPES WE ARE SUBBED IN
     */
    void sendUnregistration(Port component_port) {
        // [TEMP] Logic to unsub from all datatypes -> bibinho's brain goes here
        pthread_mutex_lock(&this->registration_space.registration_space_mutex);
        this->registration_space.ports_map[component_port] = 0;
        pthread_mutex_unlock(&this->registration_space.registration_space_mutex);
        // [TEMP] Should always be called in the componentes destructor (I think?) - Diego
    }

    /**
     *
     * @brief Subscribe a component to a new datatype
     *
     * [TEMP] We should change the name to Subscribe().
     * [TEMP] Maybe return something to show success/failure??
     */
    void sendSubscribe(Port component_port, DataType data_type) {
        // [CRITICAL REGION] announces its intention to write and blocks new readers (if first)
        pthread_mutex_lock(&subscription_space.writer_mutex[data_type]);
        subscription_space.write_count[data_type]++;
        if (subscription_space.write_count[data_type] == 1){
            sem_wait(&subscription_space.read_try[data_type]);
        }
        pthread_mutex_unlock(&subscription_space.writer_mutex[data_type]);

        // Waits for its turn to write
        sem_wait(&subscription_space.resource_access[data_type]);

        // Actually subscribes, writing in the list for that data type
        for (auto i = 1 ; i < MAX_COMPONENTS+1 ; i++){
            if (this->subscription_space.consumers[data_type][i] == 0){
                this->subscription_space.consumers[data_type][i] = component_port;
                break;
            };
        }

        // Frees the resource lock for future requests
        sem_post(&subscription_space.resource_access[data_type]);

        // [CRITICAL REGION] announces it's done writing and releases readers if there are no more writers.
        pthread_mutex_lock(&subscription_space.writer_mutex[data_type]);
            subscription_space.write_count[data_type]--;
        if (subscription_space.write_count[data_type] == 0){
            sem_post(&subscription_space.read_try[data_type]);
        }
        pthread_mutex_unlock(&subscription_space.writer_mutex[data_type]);
    }

     /**
     *
     * @brief Unsubscribe a component from a datatype
     *
     * Remove itself from sub's list and fills the gap in the vector with last from list.
     *
     * [TEMP] We should change the name to Unsubscribe().
     * [TEMP] Maybe return something to show success/failure??
     */
    void sendUnsubscribe(Port component_port, DataType data_type) {
        // [TEMP] Not currently checking to see if I am actually subscribed to that datatype -> maybe that'd be good
        auto pos = MAX_COMPONENTS;
        Port last_port;

        // [CRITICAL REGION] announces its intention to write and blocks new readers (if first)
        pthread_mutex_lock(&subscription_space.writer_mutex[data_type]);
        subscription_space.write_count[data_type]++;
        if (subscription_space.write_count[data_type] == 1){
            sem_wait(&subscription_space.read_try[data_type]);
        }
        pthread_mutex_unlock(&subscription_space.writer_mutex[data_type]);

        // Waits for its turn to write
        sem_wait(&subscription_space.resource_access[data_type]);

        // Actually unsubscribes, writing in the list for that data type
        for (auto i = 1 ; i < MAX_COMPONENTS ; i++){
            if (this->subscription_space.consumers[data_type][i] == 0){
                pos = i-1;
                break;
            };
        }
        last_port = this->subscription_space.consumers[data_type][pos];
        this->subscription_space.consumers[data_type][component_port] = last_port;
        this->subscription_space.consumers[data_type][pos] = 0;

        // Frees the resource lock for future requests
        sem_post(&subscription_space.resource_access[data_type]);

        // [CRITICAL REGION] announces it's done writing and releases readers if there are no more writers.
        pthread_mutex_lock(&subscription_space.writer_mutex[data_type]);
            subscription_space.write_count[data_type]--;
        if (subscription_space.write_count[data_type] == 0){
            sem_post(&subscription_space.read_try[data_type]);
        }
        pthread_mutex_unlock(&subscription_space.writer_mutex[data_type]);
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

    /**
     *
     * @brief Send a message to all intereseted
     *
     * Remove itself from sub's list and fills the gap in the vector with last from list.
     *
     * [TEMP] Maybe create 2 versions, one for datatype and one for port directed message
     * [TEMP] I DID THIS IMAGINING THE DATA TYPE VERSION
     * [TEMP] Maybe return something to show success/failure??
     *
     * @param buffer_index Buffer index from warehouse
     * @param type Datatype whose subscribers will be notified for this message
     */

    void sendMessage(BufferPos buffer_index, DataType data_type) {
        auto total_interested = 0;
        Port interested[MAX_COMPONENTS];

        // This structure makes sure I only read if there are no writers
        sem_wait(&subscription_space.read_try[data_type]);
        sem_post(&subscription_space.read_try[data_type]);

        // Announces intention to read
        pthread_mutex_lock(&subscription_space.reader_mutex[data_type]);
        subscription_space.read_count[data_type]++;
        if (subscription_space.read_count[data_type] == 1){
            sem_wait(&subscription_space.resource_access[data_type]);
        }
        pthread_mutex_unlock(&subscription_space.reader_mutex[data_type]);

        for (auto i = 1 ; i < MAX_COMPONENTS ; i++){
            if (this->subscription_space.consumers[data_type][i] == 0) break;
            interested[total_interested] = this->subscription_space.consumers[data_type][i];
            total_interested++;
            };

        // [CRITICAL REGION] Announces its done reading
        pthread_mutex_lock(&subscription_space.reader_mutex[data_type]);
        subscription_space.read_count[data_type]--;
        if (subscription_space.read_count[data_type] == 0){
            sem_post(&subscription_space.resource_access[data_type]);
        }
        pthread_mutex_unlock(&subscription_space.reader_mutex[data_type]);

        // [TEMP] I think writing the reference counter when the buffer is written is better,
        // [TEMP] so this logic should possibily be fully transfered to alloc (would need checking
        // [TEMP] to be sure the message is a data_type one, and not direct message...).
        // [TEMP] Maybe not though........... - Diego
        this->buffer_pool[buffer_index].ref_count = total_interested;

        for (auto i = 0 ; i < total_interested ; i++){
            this->mailboxes[interested[i]].sendMessage(buffer_index);
        }
    }
};
