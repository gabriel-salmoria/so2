#ifndef BUFFER_HPP
#define BUFFER_HPP

#include <cstddef> // For size_t

/**
 * @class Buffer
 * @brief A wrapper for a raw memory region used for network packets.
 *
 * This class does not own the memory it points to. It is simply a smart
 * container that holds a pointer to the data, along with its current size
 * and total capacity. The actual memory is managed by the NIC's buffer pool.
 * This design is central to the zero-copy architecture of the API.
 */
template <typename T>
class Buffer {
public:
    /**
     * @brief Default constructor.
     */
    Buffer(T* data_ptr = nullptr, size_t capacity = 0)
        : _data(data_ptr), _size(0), _capacity(capacity) {}

    /**
     * @brief Returns a pointer to the raw data.
     */
    T* data() {
        return _data;
    }

    /**
     * @brief Returns a const pointer to the raw data.
     */
    const T* data() const {
        return _data;
    }

    /**
     * @brief Returns the current logical size of the data in the buffer.
     */
    size_t size() const {
        return _size;
    }

    /**
     * @brief Sets the logical size of the data in the buffer.
     * @param new_size The new size. Should not exceed capacity.
     */
    void size(size_t new_size) {
        if (new_size <= _capacity) {
            _size = new_size;
        }
    }

    /**
     * @brief Returns the total capacity of the buffer.
     */
    size_t capacity() const {
        return _capacity;
    }

private:
    T* _data;           // Pointer to the actual memory block (e.g., an Ethernet::Frame)
    size_t _size;       // How much data is currently in the buffer
    size_t _capacity;   // The total size of the allocated memory block
};

#endif // BUFFER_HPP
