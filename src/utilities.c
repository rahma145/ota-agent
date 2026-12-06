#include <stdio.h>
#include <string.h>
#include <openssl/evp.h>
#include "utilities.h"

#define SERIAL_PATH "/sys/firmware/devicetree/base/serial-number"

/* this function could be used for debugging */
#if 0
void print_hash_binary(const unsigned char *hash, unsigned int hash_len)
{
    for (unsigned int i = 0; i < hash_len; i++)
    {
        for (int bit = 7; bit >= 0; bit--)
        {
            printf("%d", (hash[i] >> bit) & 1);
        }

        printf(" ");
    }

    printf("\n");
}
#endif

RetStatus calculate_sha256(const char *file_path, char *sha256_hex)
{
    RetStatus Status = STATUS_OK; 
    EVP_MD_CTX *ctx = NULL;
    char buffer[BUFFER_SIZE]; 
    unsigned char hash[SHA256_SIZE];
    unsigned int hash_len = 0;

    size_t bytes_read = 0;

    FILE *file = fopen(file_path, "rb");
    if(file)
    {
        // Create SHA256 context
        ctx = EVP_MD_CTX_new();
        if (ctx)
        {
            //Initialize SHA256
            if (EVP_DigestInit_ex(ctx, EVP_sha256(), NULL) == 1)
            {
                // Read file by bloc and update hash 
                while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) > 0)
                {
                    EVP_DigestUpdate(ctx, buffer, bytes_read);
                }

                // Finalize hash calculation
                if (EVP_DigestFinal_ex(ctx, hash, &hash_len))
                {
                    //Convert binary hash to hexadecimal
                    for (int i = 0; i < SHA256_SIZE; i++) {
                        snprintf(&sha256_hex[i * 2], 3, "%02x", hash[i]);
                    }

                    sha256_hex[SHA256_HEX_SIZE - 1] = '\0';

                    Status = STATUS_OK; 
                }
                else
                {
                    Status = STATUS_NOK; 
                }


            }
            else
            {
                Status = STATUS_NOK; 
            }
            EVP_MD_CTX_free(ctx); 
        }
        else
        {
            Status = STATUS_NOK; 
        }
        fclose(file); 
    }
    else
    {
        Status = STATUS_NOK; 
    }

    return Status; 
    
}


RetStatus get_controller_id(char *out, size_t out_len)
{
    RetStatus Status = STATUS_OK;
    char buffer[CONTROLLER_ID_SIZE];
    size_t bytes_read = 0;

    FILE *file = fopen(SERIAL_PATH, "r");
    if (file)
    {
        bytes_read = fread(buffer, 1, sizeof(buffer) - 1, file);
        if (bytes_read > 0)
        {
            buffer[bytes_read] = '\0';

            size_t len = strlen(buffer);
            while (len > 0 && (unsigned char)buffer[len - 1] < 0x20)
            {
                len--;
            }
            buffer[len] = '\0';

            if (len == 0)
            {
                printf("serial-number is empty after cleanup \n");
                Status = STATUS_NOK;
            }
            else if (len >= out_len)
            {
                printf("controller_id buffer too small \n");
                Status = STATUS_NOK;
            }
            else
            {
                snprintf(out, out_len, "%s", buffer);
                Status = STATUS_OK;
            }
        }
        else
        {
            printf("error reading serial-number file \n");
            Status = STATUS_NOK;
        }

        fclose(file);
    }
    else
    {
        printf("error opening serial-number file \n");
        Status = STATUS_NOK;
    }

    return Status;
}