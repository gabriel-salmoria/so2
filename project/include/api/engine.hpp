#ifndef SOCKET_ENGINE_HPP
#define SOCKET_ENGINE_HPP


class Engine {
public:
    // Constructor opens the raw socket
    //Engine();
    // Destructor closes it
    ~Engine() = default;

    // Method to send a raw Ethernet frame
    virtual int send(const void* data, unsigned int size) = 0;

    // Method to receive a raw Ethernet frame
    virtual int receive(void* data, unsigned int size) = 0;


//private:
//    int _socket_fd;       // Var to hold integer file descriptor for the socket
//    int _interface_index; // Var to store the name of the interface index
};

#endif
