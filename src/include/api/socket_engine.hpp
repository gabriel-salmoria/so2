#ifndef SOCKET_ENGINE_HPP
#define SOCKET_ENGINE_HPP

#include <string> // For potential use with interface names

class SocketEngine {
public:
    // Constructor opens the raw socket
    SocketEngine();
    // Destructor closes it
    ~SocketEngine();

    // Method to send a raw Ethernet frame
    int send(const void* data, unsigned int size);

    // Method to receive a raw Ethernet frame
    int receive(void* data, unsigned int size);

private:
    int _socket_fd;       // Var to hold integer file descriptor for the socket
    int _interface_index; // Var to store the name of the interface index
};

#endif