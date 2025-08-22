#ifndef ENGINE_HPP
#define ENGINE_HPP

#include <string> // For potential use with interface names

class Engine {
public:
    // Constructor opens the raw socket
    Engine();
    // Destructor closes it
    ~Engine();

    // Method to send a raw Ethernet frame
    int send(const void* data, unsigned int size);

    // Method to receive a raw Ethernet frame
    int receive(void* data, unsigned int size);

private:
    // Var to hold integer file descriptor for the socket
    int _socket_fd;

    // Var to store the name of the networke interface (like "eth0")
    // Uncomment with needed, as well as import
    //std::string _interface_name

};

#endif