#ifndef UTILITIES_H
#define UTILITIES_H

typedef enum {
    STATUS_NOK = -1, 
    STATUS_OK = 0,
} RetStatus; 


#define SHA256_SIZE 32
#define SHA256_HEX_SIZE 65
#define BUFFER_SIZE 4096
#define CONTROLLER_ID_SIZE 64

RetStatus get_controller_id(char *out, size_t out_len);

RetStatus calculate_sha256(const char *file_path, char *sha256_hex); 




#endif //UTILITIES_H