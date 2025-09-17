#ifndef BUFFER_HPP
#define BUFFER_HPP

#include <cstddef> // For size_t

// A wrapper for raw memory data for easier manipulation
template <typename T>
class Buffer {
public:
    Buffer(T* data_ptr = nullptr, size_t capacity = 0)
        : _data(data_ptr), _size(0), _capacity(capacity) {}

    // Returns a pointer to the raw data. (R/W)
    T* data() {
        return _data;
    }

    // Returns a const pointer to the raw data. (Read only)
    const T* data() const {
        return _data;
    }

    // Returns the current logical size of the data in the buffer.
    size_t size() const {
        return _size;
    }

    // Sets the logical size of the data in the buffer (within capacity).
    void size(size_t new_size) {
        if (new_size <= _capacity) {
            _size = new_size;
        }
    }

    // Returns the total capacity of the buffer.
    size_t capacity() const {
        return _capacity;
    }

private:
    T* _data;           // Pointer to the actual memory block (e.g., an Ethernet::Frame)
    size_t _size;       // How much data is currently in the buffer
    size_t _capacity;   // The total size of the allocated memory block
};

#endif // BUFFER_HPP
