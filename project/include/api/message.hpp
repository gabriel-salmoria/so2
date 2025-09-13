#ifndef MESSAGE_HPP
#define MESSAGE_HPP

#include <vector>   // Required for std::vector, which manages the message's data buffer.
#include <cstdint>  // Required for fixed-width types like uint8_t.
#include <cstring>  // Required for memcpy, used to safely copy data into the buffer.
#include <iostream>
#include <iomanip> // to format in hexadecimal
// Class responsible for abstracting data pointers for communicators
class Message {
public:

    static constexpr size_t UNIT_SIZE = 8; // 8 bytes para armazenar a unidade (ex: km/h)
    // Constructor for empty message with unknown future size, used for receive
    Message() = default;

    // Create a message and loads "size" bytes of data from "data" pointer to it
    Message(const void* data, size_t size) {
        setData(data, size);
    }

    // NOVO: Construtor para dados estruturados com unidade de medida
    Message(const std::string& unit, const void* data, size_t data_size) {
        setData(unit, data, data_size);
    }

    // Copies "size" byters from "data" pointer
    void setData(const void* data, size_t size) {
        const uint8_t* byte_ptr = static_cast<const uint8_t*>(data);   // Cast the void pointer to a byte pointer
        _data.assign(byte_ptr, byte_ptr + size);                       // and assign the data to the vector
    }

        // setter to create a structured message
    void setData(const std::string& unit, const void* data, size_t data_size) {
        // Redimensiona o buffer para conter o cabeçalho da unidade + os dados
        _data.resize(UNIT_SIZE + data_size);

        // Copia a string da unidade, garantindo o preenchimento com nulos
        // e a terminação nula para segurança.
        std::memset(_data.data(), 0, UNIT_SIZE);
        std::strncpy(reinterpret_cast<char*>(_data.data()), unit.c_str(), UNIT_SIZE - 1);

        // Copia o payload de dados brutos logo após o cabeçalho da unidade
        std::memcpy(_data.data() + UNIT_SIZE, data, data_size);
    }

    // extracts the unit of measurement from the 
    std::string getUnit() const {
        if (_data.size() < UNIT_SIZE) {
            return "[invalid_size]";
        }
        // Creates the string with size UNIT_SIZE, ignoring any inner '\0'.
        return std::string(reinterpret_cast<const char*>(_data.data()), UNIT_SIZE);
    }

    // Returns a pointer to the beginning of the raw data (after the unit)
    const void* getDataPayload() const {
        if (_data.size() <= UNIT_SIZE) {
            return nullptr;
        }
        return _data.data() + UNIT_SIZE;
    }

    // return the size raw data only
    size_t getDataPayloadSize() const {
        if (_data.size() <= UNIT_SIZE) {
            return 0;
        }
        return _data.size() - UNIT_SIZE;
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
