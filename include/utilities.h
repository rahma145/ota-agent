#ifndef UTILITIES_H
#define UTILITIES_H

/**
 * @brief Standard return status codes for application functions.
 * 
 * This enumeration provides a consistent way to report success or failure 
 * across the module's API.
 */
typedef enum {
    STATUS_NOK = -1, 
    STATUS_OK = 0,
} RetStatus; 


#define SHA256_SIZE 32
#define SHA256_HEX_SIZE 65
#define BUFFER_SIZE 4096
#define CONTROLLER_ID_SIZE 64


/**
 * @brief Retrieves the unique controller ID from the system's serial number file.
 * 
 * This function reads the content of the file specified by SERIAL_PATH (
 * /sys/firmware/devicetree/base/serial-number), cleans up any trailing whitespace 
 * or control characters, and copies the resulting identifier into the provided buffer.
 * The controller ID is used to uniquely identify the device when communicating with 
 * the HawkBit server.
 * 
 * @param out       Output buffer where the controller ID string will be stored
 * @param out_len   Size of the output buffer in bytes (including space for null terminator)
 * 
 * @return RetStatus  STATUS_OK if the ID was successfully read and copied,
 *                    STATUS_NOK if the file cannot be opened, is empty, contains only 
 *                    whitespace, or if the output buffer is too small.
 * 
 */
RetStatus get_controller_id(char *out, size_t out_len);

/**
 * @brief Calculates the SHA256 hash of a file and returns it as a hexadecimal string.
 * 
 * This function reads the specified file in binary mode, processes it in chunks 
 * to optimize memory usage, and computes its SHA256 digest using OpenSSL's EVP API. 
 * The resulting binary hash is then converted into a lowercase hexadecimal string.
 * 
 * @param file_path   Path to the file whose checksum needs to be calculated
 * @param sha256_hex  Output buffer where the hexadecimal hash string will be stored.
 *                    Must be at least SHA256_HEX_SIZE (65) bytes long to accommodate 
 *                    64 hex characters plus the null terminator.
 * 
 * @return RetStatus  STATUS_OK if the hash was successfully calculated,
 *                    STATUS_NOK if the file cannot be opened, memory allocation fails, 
 *                    or an OpenSSL error occurs during computation.
 * 
 * 
 * @see EVP_MD_CTX_new(), EVP_DigestInit_ex(), EVP_DigestUpdate(), EVP_DigestFinal_ex()
 * 
 */
RetStatus calculate_sha256(const char *file_path, char *sha256_hex); 




#endif //UTILITIES_H