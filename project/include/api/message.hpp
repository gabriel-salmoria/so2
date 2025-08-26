#ifndef MESSAGE_HPP
#define MESSAGE_HPP

#include <vector>   // Required for std::vector, which manages the message's data buffer.
#include <cstdint>  // Required for fixed-width types like uint8_t.
#include <cstring>  // Required for memcpy, used to safely copy data into the buffer.

// Class responsible for abstracting data pointers for communicators
class Message {
public:
    // Constructor for empty message with unknown future size, used for receive
    Message() = default;

    // Create a message and loads "size" bytes of data from "data" pointer to it
    Message(const void* data, size_t size) {
        setData(data, size);
    }

    // Copies "size" byters from "data" pointer
    void setData(const void* data, size_t size) {
        const uint8_t* byte_ptr = static_cast<const uint8_t*>(data);   // Cast the void pointer to a byte pointer
        _data.assign(byte_ptr, byte_ptr + size);                       // and assign the data to the vector
    }

    // Resize the data buffer to a new size
    void resize(size_t new_size) {
        _data.resize(new_size);
    }

    // Returns void pointer to the data -> READ / WRITE
    void* data() {
        return _data.data();
    }

    // Return void pointer to the data -> READ ONLY
    const void* data() const {
        return _data.data();
    }

    // Return the size of the data stored in the buffer
    size_t size() const {
        return _data.size();
    }

    // Returns the total allocated capacity of the internal buffer
    size_t capacity() const {
        return _data.capacity();
    }

private:
    // The internal buffer that holds the message data.
    std::vector<uint8_t> _data;
};

#endif // MESSAGE_HPP
