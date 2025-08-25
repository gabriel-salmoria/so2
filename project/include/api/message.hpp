#ifndef MESSAGE_HPP
#define MESSAGE_HPP

// --- Standard Library Imports ---

#include <vector>   // Required for std::vector, which manages the message's data buffer.
#include <cstdint>  // Required for fixed-width types like uint8_t, a good practice for raw data.
#include <cstring>  // Required for memcpy, used to safely copy data into the buffer.

/**
 * @class Message
 * @brief A container for application-level data to be sent or received.
 *
 * This class acts as a clean abstraction over a raw data buffer. It manages its own
 * memory, preventing leaks and making it safer to pass data between the application
 * and the communication stack.
 */
class Message {
public:
    // --- Constructors ---

    /**
     * @brief Default constructor. Creates an empty message.
     */
    Message() = default;

    /**
     * @brief Constructs a message by copying data from a raw pointer.
     * @param data A pointer to the data to be copied.
     * @param size The number of bytes to copy from the data pointer.
     */
    Message(const void* data, size_t size) {
        setData(data, size);
    }

    // --- Public Methods ---

    /**
     * @brief Sets or replaces the message's content by copying from a raw pointer.
     * @param data A pointer to the data to be copied.
     * @param size The number of bytes to copy.
     */
    void setData(const void* data, size_t size) {
        // Cast the void pointer to a byte pointer
        const uint8_t* byte_ptr = static_cast<const uint8_t*>(data);
        // Assign the data to the vector
        _data.assign(byte_ptr, byte_ptr + size);
    }

    /**
     * @brief Resizes the internal buffer to a specific size.
     * Useful for preparing a message to receive data of a known size.
     * @param new_size The desired size of the buffer in bytes.
     */
    void resize(size_t new_size) {
        _data.resize(new_size);
    }

    /**
     * @brief Provides a non-const pointer to the raw internal data buffer.
     * Use this when you need to pass the buffer to a function that will fill it (e.g., receive).
     * @return A void pointer to the start of the data.
     */
    void* data() {
        return _data.data();
    }

    /**
     * @brief Provides a const pointer to the raw internal data buffer.
     * Use this for read-only access to the data.
     * @return A const void pointer to the start of the data.
     */
    const void* data() const {
        return _data.data();
    }

    /**
     * @brief Returns the current size of the message's data in bytes.
     * @return The size of the data.
     */
    size_t size() const {
        return _data.size();
    }

private:
    // The internal buffer that holds the message data.
    // Using a vector handles all memory allocation and deallocation automatically.
    std::vector<uint8_t> _data;
};

#endif // MESSAGE_HPP
