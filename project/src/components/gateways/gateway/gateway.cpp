#include "api/rt_csvp.hpp"
#include "gateway.hpp"
#include "helpers/shm_layout.hpp"
#include "helpers/packets.hpp"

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

int Gateway::checkMailbox() {
    GatewayRequest req = this->shm_layout->gateway_mailbox.getRequest();
    switch (req.message_type) {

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

    if (false){
        // Antigo:
        // Message msg(&buffer.payload, sizeof(buffer.payload));
        // _communicator->send(&msg);
        
        // Novo: 
        _communicator->send(&buffer.payload, sizeof(buffer.payload));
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
    std::uniform_int_distribution<> sleep_dist(2000, 3000);

    while (true) {
        AppPacket packet_to_send;

        auto addr = this->_communicator->getAddress().paddr();

        for (int i = 0; i < 6; ++i) {
            packet_to_send.sender_mac[i] = static_cast<uint8_t>(addr.bytes[i]);
        }

        packet_to_send.new_flag = 1;
        packet_to_send.value = value_dist(gen);

        // Antigo
        //Message message_to_send(&packet_to_send, sizeof(packet_to_send));
        //this->_communicator->send(&message_to_send);
        // Novo
        this->_communicator->send(&packet_to_send, sizeof(packet_to_send));
        
        auto now = now_us();
        std::cout << "[Remetente] >>> Mensagem enviada. Dados: " << packet_to_send.value
        << " Timestamp: " << now << std::endl;

        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_dist(gen)));
    }
}


void Gateway::RTTReceiver(){
    while (true) {
        Message incoming_message;
        incoming_message.resize(sizeof(AppPacket));

        // A chamada receive() do communicator é bloqueante
        bool success = this->_communicator->receive(&incoming_message);

        AppPacket* packet = reinterpret_cast<AppPacket*>(incoming_message.data());
        auto now = now_us();

        std::cout << "[Receptor] <<< Mensagem recebida | Dados: " << packet->value << " | New: " << (int)packet->new_flag
        << " Timestamp: " << now << std::endl;

        if (packet->new_flag == 1) {
            AppPacket reply_packet;

            auto addr = this->_communicator->getAddress().paddr();

            for (int i = 0; i < 6; ++i) {
                reply_packet.sender_mac[i] = static_cast<uint8_t>(addr.bytes[i]);
            }
            reply_packet.new_flag = 0; // Marca como resposta
            reply_packet.value = packet->value;

            // Antigo
            // Message reply_message(&reply_packet, sizeof(reply_packet));
            // this->_communicator->send(&reply_message); // Usa o broadcast para responder
            // Novo
            this->_communicator->send(&reply_packet, sizeof(reply_packet));

            
        }
    }
}


void Gateway::process(){

}
void Gateway::shutdown(){

}
void Gateway::handleMessage(const Message& msg){

}
