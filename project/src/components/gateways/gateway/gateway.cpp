#include "api/rt_csvp.hpp"
#include "gateway.hpp"
#include "api/shm_layout.hpp"
#include "api/packets.hpp"

#include <semaphore.h>
#include <chrono>
#include <random>


#include <stdexcept>
#include <sys/shm.h>
#include <fstream>
Gateway::Gateway(int gateway_id, Communicator<RT_CSVP>* comm) : Component<RT_CSVP>(gateway_id, "GATEWAY", comm) {

    std::ofstream("shmfile").close();

    key_t key = ftok("shmfile", SHARED_MEMORY_KEY);
    int shmid = shmget(key, sizeof(SharedMemoryLayout), IPC_CREAT | 0666);
    void* shm_ptr = shmat(shmid, nullptr, 0);
    shm_layout = static_cast<SharedMemoryLayout*>(shm_ptr);

    if (!this->shm_layout) {
        throw std::runtime_error("Gateway: Shared memory layout is null.");
    }

    new (this->shm_layout) SharedMemoryLayout();
    this->shm_layout->SetupMemory();
    this->isGateway = true;
}

Gateway::~Gateway() {
}

int Gateway::registerComponent() {
    for (int port = 0; port < MAX_COMPONENTS; port++) {
        if (!this->bitmap[port]) {
            this->bitmap[port] = true;

            this->shm_layout->answerRegistration(port);

            return port;
        }
    }

    int error_id = -1;
    return error_id;
}


int Gateway::unregisterComponent(Port component_port) {
    bool isValidPort = (component_port >= 0 && component_port < MAX_COMPONENTS && this->bitmap[component_port]);
    if (!isValidPort) {
        int error_code = -1;
        return error_code;
    }

    this->bitmap[component_port] = false;

    for (DataType data : this->subscriptions[component_port]){
        this->consumers[data].remove(component_port);
    }

    int success_code = 0;
    return success_code;
}


int Gateway::registerConsumer(Port component_port, DataType dataType) {
    this->subscriptions[component_port].push_back(dataType);
    this->consumers[dataType].push_back(component_port);

    int success_code = 0;
    return success_code;
}


int Gateway::unregisterConsumer(Port component_port, DataType dataType) {
    bool isValidPort = (component_port >= 0 && component_port < MAX_COMPONENTS && this->bitmap[component_port]);
    if (!isValidPort) {
        int error_code = -1;
        return error_code;
    }

    this->subscriptions[component_port].remove(dataType);
    this->consumers[dataType].remove(component_port);

    int success_code = 1;
    return success_code;
}


int Gateway::checkMailbox() {
    GatewayRequest req = this->shm_layout->gateway_mailbox.getRequest();
    switch (req.message_type) {

        case MESSAGE_TYPE_REGISTER: {
            return this->registerComponent();
        }

        case MESSAGE_TYPE_UNREGISTER: {
            DataBuffer buffer;
            this->shm_layout->readBuffer(buffer, req.buffer_index);
            return this->unregisterComponent(buffer.port);
        }

        case MESSAGE_TYPE_SUBSCRIBE: {
            DataBuffer buffer;
            this->shm_layout->readBuffer(buffer, req.buffer_index);
            return this->registerConsumer(buffer.port, buffer.data_type);
        }

        case MESSAGE_TYPE_UNSUBSCRIBE: {
            DataBuffer buffer;
            this->shm_layout->readBuffer(buffer, req.buffer_index);
            return this->unregisterConsumer(buffer.port, buffer.data_type);
        }

        case MESSAGE_TYPE_SEND: {
            return this->handleMessageRequest(req);
        }

        default: {
            return -1;
        }
    }
}

int Gateway::handleMessageRequest(GatewayRequest req) {

    DataBuffer& buffer = this->shm_layout->buffer_pool[req.buffer_index];

    DataType data_type = buffer.data_type;


    if (buffer.phys_port) {
        // do something with physical port (not implemented (i think))
        Message msg(&buffer.payload, sizeof(buffer.payload));
        _communicator->send(&msg);
    }

    if (this->consumers.find(data_type) == this->consumers.end()) {
        return -1;
    }

    buffer.ref_count.store(this->consumers[data_type].size());

    for (Port consumer_port : this->consumers[data_type]) {
        this->shm_layout->mailboxes[consumer_port].sendMessage(req.buffer_index);
    }

    return 0;
}



void Gateway::initialize() {

    rtt_sender_thread = std::thread(&Gateway::RTTSender, this);
    rtt_receiver_thread = std::thread(&Gateway::RTTReceiver, this);

    while (true){
        sem_wait(&this->shm_layout->gateway_mailbox.gateway_semaphore);
        checkMailbox();
    }
}

void Gateway::RTTSender(){
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> value_dist(1, 10000);
    std::uniform_int_distribution<> sleep_dist(2000, 5000);

    while (true) {
        AppPacket packet_to_send;

        auto addr = this->_communicator->getAddress().paddr();

        for (int i = 0; i < 6; ++i) {
            packet_to_send.sender_mac[i] = static_cast<uint8_t>(addr.bytes[i]);
        }

        packet_to_send.new_flag = 1;
        packet_to_send.value = value_dist(gen);

        Message message_to_send(&packet_to_send, sizeof(packet_to_send));

        this->_communicator->send(&message_to_send);
        std::cout << "[Remetente] >>> Mensagem enviada. Dados: " << packet_to_send.value << std::endl;

        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_dist(gen)));
    }
}


void Gateway::RTTReceiver(){
    while (true) {
        Message incoming_message;
        incoming_message.resize(sizeof(AppPacket));

        // A chamada receive() do communicator é bloqueante
        bool success = this->_communicator->receive(&incoming_message);

        if (success && incoming_message.size() == sizeof(AppPacket)) {
            AppPacket* packet = reinterpret_cast<AppPacket*>(incoming_message.data());

            // Não processa pacotes enviados por nós mesmos
            if (memcmp(packet->sender_mac, this->_communicator->getAddress().paddr().bytes, 6) == 0) {
                continue;
            }

            std::cout << "[Receptor] <<< Mensagem recebida | Dados: " << packet->value << " | New: " << (int)packet->new_flag << std::endl;

            // Lógica de retransmissão
            if (packet->new_flag == 1) {
                AppPacket reply_packet;

                auto addr = this->_communicator->getAddress().paddr();

                for (int i = 0; i < 6; ++i) {
                    reply_packet.sender_mac[i] = static_cast<uint8_t>(addr.bytes[i]);
                }
                reply_packet.new_flag = 0; // Marca como resposta
                reply_packet.value = packet->value;

                Message reply_message(&reply_packet, sizeof(reply_packet));

                this->_communicator->send(&reply_message); // Usa o broadcast para responder
            }
        }
    }
}


void Gateway::process(){

}
void Gateway::shutdown(){

}
void Gateway::handleMessage(const Message& msg){

}
