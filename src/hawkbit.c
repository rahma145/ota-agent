#include <stdlib.h>
#include <string.h>
#include "hawkbit.h"

#define MAX_STR_LEN 256

#define MAX_HEADER_LEN 300

/**
 * @brief libcurl write callback function to accumulate response data into a buffer.
 * 
 * This function is called by libcurl whenever a chunk of data is received from the server.
 * It dynamically reallocates the target buffer to accommodate the new data, copies the 
 * received bytes, and ensures the buffer remains null-terminated for safe string handling.
 * 
 * @param ptr       Pointer to the data received from the server
 * @param size      Size of each data element in bytes
 * @param nmemb     Number of data elements received
 * @param userdata  Pointer to user-defined data (expected to be a struct buf*)
 * 
 * @return size_t   The number of bytes actually handled. If this value differs from 
 *                  (size * nmemb), libcurl will abort the transfer and return an error.
 *                  Returns 0 if memory reallocation fails.
 * 
 * @see curl_easy_setopt(), CURLOPT_WRITEFUNCTION
 */
static size_t write_cb(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    size_t data_len = nmemb * size ;
    struct buf* buffer = userdata; 
    char *tmp = realloc(buffer->data, buffer->len + data_len +1); 
    if (!tmp) return 0; 
    buffer->data = tmp; 
    memcpy(buffer->data + buffer->len, ptr, data_len); 
    buffer->len += data_len; 

    buffer->data[buffer->len] = '\0'; 
    
    return data_len ; 
}


/**
 * @brief libcurl write callback function to save response data directly to a file.
 * 
 * This function is called by libcurl whenever a chunk of data is received from the server.
 * Instead of storing the data in memory, it writes the received bytes directly to an 
 * open file stream using standard I/O operations. This approach is memory-efficient for 
 * large downloads as it avoids loading the entire file into RAM.
 * 
 * @param ptr       Pointer to the data received from the server
 * @param size      Size of each data element in bytes
 * @param nmemb     Number of data elements received
 * @param userdata  Pointer to user-defined data (expected to be a FILE* pointer)
 * 
 * @return size_t   The number of bytes actually written to the file. If this value differs 
 *                  from (size * nmemb), libcurl will abort the transfer and return an error.
 * 
 * @see curl_easy_setopt(), CURLOPT_WRITEFUNCTION, fwrite()
 * 
 */
static size_t write_file_cb(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    FILE *f = userdata; 
    return fwrite(ptr, size, nmemb, f);
}

RetStatus hawkbit_poll(const char *base_url, const char *tenant, const char *controller_id, const char *token, struct buf *out)
{
    char url[MAX_URL_SIZE]; 
    RetStatus Status = STATUS_OK; 

    snprintf(url, sizeof(url), "%s/%s/controller/v1/%s", base_url, tenant, controller_id);
    Status = hawkbit_get(url, token, out); 
    
    return Status; 
}

RetStatus hawkbit_has_update(const char *json_text, char *href_out, size_t href_len)
{
    RetStatus Status = STATUS_OK; 
    cJSON * root = cJSON_Parse(json_text);
    if(root)
    {
        //root found 
        printf("root found \n"); 
        cJSON *links = cJSON_GetObjectItemCaseSensitive(root, "_links"); 
        if(cJSON_IsObject(links))
        {
            //links found 
            printf("links found \n"); 
            cJSON *deploymentBase = cJSON_GetObjectItemCaseSensitive(links, "deploymentBase");
            if(cJSON_IsObject(deploymentBase))
            {
                // deploymentBase found
                printf ("deploymentBase found \n"); 
                cJSON *href = cJSON_GetObjectItemCaseSensitive(deploymentBase, "href"); 
                
                if (cJSON_IsString(href) && (href->valuestring))
                {
                    if((href_out != NULL) && (href_len != 0))
                    {
                        snprintf(href_out, href_len, "%s", href->valuestring);
                        Status = STATUS_OK; 
                    }
                    else
                    {
                        // wrong arguments 
                        printf("wrong arguments \n"); 
                        Status = STATUS_NOK; 
                    }
                }
                else
                {
                    //href not string
                    printf("href is not string \n"); 
                    Status = STATUS_NOK; 
                }
            }
            else
            {
                //deploymentBase not found
                printf("object deploymentBase not found \n"); 
                Status = STATUS_NOK; 
            }
        }
        else
        {
            // links not found
            printf("object links not found \n"); 
            Status = STATUS_NOK; 
        }
    }
    else
    {
        // root is NULL
        printf("root is NULL \n"); 
        Status = STATUS_NOK; 
    }
    cJSON_Delete(root);
    return Status; 
    
}

RetStatus hawkbit_get(const char *url, const char *token, struct buf *out)
{

    RetStatus Status = STATUS_NOK; 
    char auth_header[MAX_HEADER_LEN]; 
    curl_global_init(CURL_GLOBAL_ALL);
    CURL *h = curl_easy_init(); 

    snprintf(auth_header, sizeof(auth_header), "Authorization: GatewayToken %s", token); 

    if (h)
    {
        printf("Creating the handle OK \n"); 
        struct curl_slist *headers = NULL;
        headers = curl_slist_append(headers, auth_header);

        curl_easy_setopt(h, CURLOPT_URL, url);
        curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, write_cb);
        curl_easy_setopt(h, CURLOPT_WRITEDATA, out);
        curl_easy_setopt(h, CURLOPT_CAINFO, HAWKBIT_CERT);

        CURLcode result; 
        //executing the get request
        result = curl_easy_perform(h); 

        if (result == CURLE_OK)
        {
            printf("\n========== HAWKBIT RESPONSE ==========\n");
            if(out->data)
            {
                printf("%s\n", out->data);
            }
            printf("======================================\n");
            printf("Executing http request OK \n"); 
            long code = 0; 
            curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code); 
            if (code == CODE_RESPONSE_OK)
            {
                //getting info OK 
                printf("Getting info OK \n"); 
                Status = STATUS_OK; 
            }
            else 
            {
                printf("Getting info NOK \n");
                Status = STATUS_NOK; 
            }
        }
        else 
        {
            printf("Executing http request NOK and curl code = %d and url = %s \n", result,url); 
            Status = STATUS_NOK; 
        }
        curl_slist_free_all(headers); 
    }
    else
    {
        printf("Creating the handle NOK \n"); 
        Status = STATUS_NOK; 
    }

    curl_easy_cleanup(h); 
    curl_global_cleanup(); 
        
    return Status; 

}
RetStatus hawkbit_parse_deployment(char* response, struct artifact_info* info)
{
    RetStatus Status = STATUS_OK; 
    cJSON * root = cJSON_Parse(response);
    if(root)
    {
        cJSON *deployment = cJSON_GetObjectItemCaseSensitive(root, "deployment"); 
        if (deployment)
        {
            printf("deployment object found \n"); 
            cJSON *chunks = cJSON_GetObjectItemCaseSensitive(deployment, "chunks"); 
            if (cJSON_IsArray(chunks))
            {
                printf("chunks found \n"); 
                cJSON *chunk = cJSON_GetArrayItem(chunks, 0);
                cJSON *artifacts_array = cJSON_GetObjectItemCaseSensitive(chunk, "artifacts");
                if (cJSON_IsArray(artifacts_array))
                {
                    printf("artifacts is an array \n"); 
                    cJSON *artifact = cJSON_GetArrayItem(artifacts_array, 0); 
                    if (cJSON_IsObject(artifact))
                    {
                        printf("artifact is an object \n"); 
                        // Filename
                        cJSON *filename = cJSON_GetObjectItemCaseSensitive(artifact, "filename");
                        if(cJSON_IsString(filename))
                        {
                            printf("filename is a string \n"); 
                            strncpy(info->filename, filename->valuestring, MAX_FILENAME_SIZE - 1); 
                            info->filename[MAX_FILENAME_SIZE-1] = '\0';

                        }

                        // sha256
                        cJSON *hashes = cJSON_GetObjectItemCaseSensitive(artifact, "hashes");
                        if (cJSON_IsObject(hashes))
                        {
                            printf("hashes is a string \n");
                            cJSON *sha256 = cJSON_GetObjectItemCaseSensitive(hashes, "sha256");
                            if (cJSON_IsString(sha256))
                            {
                                printf("sha256 is a string \n"); 
                                strncpy(info->sha256, sha256->valuestring, MAX_SHA_SIZE - 1); 
                            }
                        }

                        // Size
                        cJSON *size = cJSON_GetObjectItemCaseSensitive(artifact, "size");
                        if (cJSON_IsNumber(size))
                        {
                            printf("size is a number \n"); 
                            info->size = size->valuedouble; 
                        }

                        // URL
                        cJSON *links = cJSON_GetObjectItemCaseSensitive(artifact, "_links");
                        if (cJSON_IsObject(links))
                        {
                            printf("links is an object \n"); 
                            cJSON *download_http = cJSON_GetObjectItemCaseSensitive(links, "download-http");
                            if (cJSON_IsObject(download_http))
                            {
                                printf("download_http is an object \n"); 
                                cJSON *href = cJSON_GetObjectItemCaseSensitive(download_http, "href");
                                if (cJSON_IsString(href))
                                {
                                    printf("href is a string \n"); 
                                    strncpy(info->download_url, href->valuestring, MAX_URL_SIZE - 1);
                                }
                                 
                            }
                        }

                        Status = STATUS_OK; 
                    }
                    else
                    {
                        printf("artifact is not an object \n"); 
                        Status = STATUS_NOK; 
                    }
                }
                else
                {
                    printf("artifacts is not an array \n"); 
                    Status = STATUS_NOK; 
                }
            }
            else
            {
                printf("chunks not found \n"); 
                Status = STATUS_NOK; 
            }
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
    cJSON_Delete(root); 

    return Status; 

}

RetStatus hawkbit_download(const char *url, const char *token, const char *dest_path)
{
    RetStatus Status = STATUS_OK; 

    FILE *f = fopen(dest_path, "wb");
    if (f) 
    {
        char auth_header[MAX_HEADER_LEN]; 
        curl_global_init(CURL_GLOBAL_ALL);
        CURL *h = curl_easy_init(); 

        snprintf(auth_header, sizeof(auth_header), "Authorization: GatewayToken %s", token); 

        if (h)
        {
            printf("Creating the handle OK \n"); 
            struct curl_slist *headers = NULL;
            headers = curl_slist_append(headers, auth_header);

            curl_easy_setopt(h, CURLOPT_URL, url);
            curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
            curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, write_file_cb);
            curl_easy_setopt(h, CURLOPT_WRITEDATA, f);
            curl_easy_setopt(h, CURLOPT_CAINFO, HAWKBIT_CERT);

            CURLcode result; 
            result = curl_easy_perform(h); 

            if (result == CURLE_OK)
            {
                printf("Executing http request OK \n"); 
                long code = 0; 
                CURLcode info_res = curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);

                if (info_res != CURLE_OK)
                {
                    fprintf(stderr, "curl_easy_getinfo failed: %s\n",
                            curl_easy_strerror(info_res));
                    Status = STATUS_NOK;
                }
                else if (code == CODE_RESPONSE_OK)
                {
                    printf("HTTP request successful\n");
                    Status = STATUS_OK;
                }
                else
                {
                    printf("HTTP request failed with status code: %ld\n", code);
                    Status = STATUS_NOK;
                }
            }
            else 
            {
                printf("Executing http request NOK and curl code = %d and url = %s \n", result,url); 
                Status = STATUS_NOK; 
            }
            curl_slist_free_all(headers); 
        }
        else
        {
            printf("Creating the handle NOK \n"); 
            Status = STATUS_NOK; 
        }

        curl_easy_cleanup(h); 
        curl_global_cleanup();

        fclose(f); 

    }
    else
    {
        Status = STATUS_NOK; 
    }
    

    return Status;
}

RetStatus hawkbit_send_feedback(const char *url, const char *token, cJSON* json_body)
{
    RetStatus Status = STATUS_OK; 

    char auth_header[MAX_HEADER_LEN]; 
    char content_type_header[MAX_HEADER_LEN]; 
    curl_global_init(CURL_GLOBAL_ALL);
    CURL *h = curl_easy_init(); 

    snprintf(auth_header, sizeof(auth_header), "Authorization: GatewayToken %s", token); 
    snprintf(content_type_header, sizeof(content_type_header), "Content-Type: application/json");

    if (h)
    {
        char *json_str = cJSON_PrintUnformatted(json_body);
        if (json_str)
        {
            printf("Creating the handle OK \n"); 
            struct curl_slist *headers = NULL;
            headers = curl_slist_append(headers, auth_header);
            headers = curl_slist_append(headers, content_type_header);

            curl_easy_setopt(h, CURLOPT_URL, url);
            curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
            curl_easy_setopt(h, CURLOPT_POSTFIELDS, json_str); 
            curl_easy_setopt(h, CURLOPT_CAINFO, HAWKBIT_CERT);
            CURLcode result; 
            result = curl_easy_perform(h); 

            if (result == CURLE_OK)
            {
                printf("Executing http request OK \n"); 
                long code = 0; 
                CURLcode info_res = curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);

                if (info_res != CURLE_OK)
                {
                    fprintf(stderr, "curl_easy_getinfo failed: %s\n",
                            curl_easy_strerror(info_res));
                    Status = STATUS_NOK;
                }
                else
                {
                    if (code == CODE_RESPONSE_OK || code == CODE_RESPONSE_OK_204) { Status = STATUS_OK; }
                    else { Status = STATUS_NOK; }
                }
            }
            else 
            {
                printf("Executing http request NOK and curl code = %d and url = %s \n", result,url); 
                Status = STATUS_NOK; 
            }
            curl_slist_free_all(headers); 

            free(json_str); 
            json_str = NULL; 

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

    curl_easy_cleanup(h); 
    curl_global_cleanup();

    return Status; 
}

RetStatus hawkbit_build_feedback_json(const char *execution, const char *finished, cJSON **object)
{
    RetStatus Status = STATUS_OK; 
    *object= cJSON_CreateObject(); 
    if (*object)
    {
        cJSON *StatusObject = cJSON_CreateObject();
        if (StatusObject)
        {
            cJSON_AddStringToObject(StatusObject, "execution", execution); 
            cJSON *ResultObject = cJSON_CreateObject();
            if (ResultObject)
            {
                cJSON_AddStringToObject(ResultObject, "finished", finished); 
                cJSON_AddItemToObject(StatusObject, "result", ResultObject); 
                cJSON_AddItemToObject(*object, "status", StatusObject); 
            }
            else
            {
                printf("error creating result object \n"); 
                Status = STATUS_NOK; 
            }
        }
        else
        {
            printf("error creating status object \n"); 
            Status = STATUS_NOK; 
        }
    }
    else
    {
        printf("error creating object json \n"); 
        Status = STATUS_NOK; 
    }

    return Status; 
}


RetStatus hawkbit_extract_action_id(const char *href, long *action_id)
{
    int lus = sscanf(href, "%*[^/]//%*[^/]/%*[^/]/%*[^/]/%*[^/]/%*[^/]/%*[^/]/%ld", action_id);
    if(lus == 1)
    {
        return STATUS_OK; 
    }
    else
    {
        return STATUS_NOK; 
    }
}


RetStatus hawkbit_has_cancel(const char *json_text, char *href_out, size_t href_len)
{
    RetStatus Status = STATUS_OK; 
    cJSON * root = cJSON_Parse(json_text);
    if(root)
    {
        //root found 
        printf("root found \n"); 
        cJSON *links = cJSON_GetObjectItemCaseSensitive(root, "_links"); 
        if(cJSON_IsObject(links))
        {
            //links found 
            printf("links found \n"); 
            cJSON *cancelAction = cJSON_GetObjectItemCaseSensitive(links, "cancelAction");
            if(cJSON_IsObject(cancelAction))
            {
                // cancelAction found
                printf ("cancelAction found \n"); 
                cJSON *href = cJSON_GetObjectItemCaseSensitive(cancelAction, "href"); 
                
                if (cJSON_IsString(href) && (href->valuestring))
                {
                    if((href_out != NULL) && (href_len != 0))
                    {
                        snprintf(href_out, href_len, "%s", href->valuestring);
                        Status = STATUS_OK; 
                    }
                    else
                    {
                        // wrong arguments 
                        printf("wrong arguments \n"); 
                        Status = STATUS_NOK; 
                    }
                }
                else
                {
                    //href not string
                    printf("href is not string \n"); 
                    Status = STATUS_NOK; 
                }
            }
            else
            {
                //cancelAction not found
                printf("object cancelAction not found \n"); 
                Status = STATUS_NOK; 
            }
        }
        else
        {
            // links not found
            printf("object links not found \n"); 
            Status = STATUS_NOK; 
        }
    }
    else
    {
        // root is NULL
        printf("root is NULL \n"); 
        Status = STATUS_NOK; 
    }
    cJSON_Delete(root);
    return Status; 

}
