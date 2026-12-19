#ifndef HAWKBIT_H
#define HAWKBIT_H

#include <curl/curl.h>
#include <cjson/cJSON.h>
#include "utilities.h"

/* Maximum length for artifact filenames  */
#define MAX_FILENAME_SIZE 256

/* Maximum length for SHA256 hash in hexadecimal format */
#define MAX_SHA_SIZE 65

/* Maximum length for URL */
#define MAX_URL_SIZE 512

/* code response OK for hawkbit */
#define CODE_RESPONSE_OK 200
#define CODE_RESPONSE_OK_204 204


/* Path on the device for hawkbit server certificate */
#define HAWKBIT_CERT "/etc/ota-agent/hawkbit-ca.pem"

/**
 * @brief Structure containing metadata about a software artifact to be deployed.
 */
typedef struct artifact_info {
    char filename[MAX_FILENAME_SIZE];
    char sha256[MAX_SHA_SIZE];
    char download_url[MAX_URL_SIZE];
    long size;
} artifact_info;


struct buf { char *data; size_t len; };


/**
 * @brief Polls HawkBit server for deployment actions and configuration updates.
 * 
 * This function constructs the appropriate HawkBit API URL and performs a GET request
 * to check for pending software updates from the HawkBit management server.
 * 
 * @param base_url      The base URL of the HawkBit server
 * @param tenant        The tenant identifier for multi-tenant HawkBit installations
 * @param controller_id The unique identifier of the device/controller polling the server
 * @param token         Authentication token
 * @param out           Pointer to a buffer structure where the server response will be stored
 * 
 * @return RetStatus    STATUS_OK if the poll was successful, STATUS_NOK code otherwise
 * 
 * @note The response buffer (out) should be properly initialized before calling this function.
 *       The caller is responsible for freeing any allocated memory in the buffer after use.
 * 
 * @see hawkbit_get()
 * 
 */
RetStatus hawkbit_poll(const char *base_url, const char *tenant, const char *controller_id, const char *token, struct buf *out); 

/**
 * @brief Checks if a HawkBit deployment update is available in the JSON response.
 * 
 * This function parses a JSON response from the HawkBit server and extracts the 
 * deployment base URL (href) if an update is available. The presence of a 
 * "deploymentBase" link in the "_links" object indicates that a software update 
 * or deployment action is pending for the device.
 * 
 * @param json_text   JSON string received from HawkBit server containing deployment information
 * @param href_out    Output buffer where the deployment base URL will be stored
 * @param href_len    Size of the output buffer in bytes (including null terminator)
 * 
 * @return RetStatus  STATUS_OK if a deployment update is found and href extracted successfully,
 *                    STATUS_NOK if no update is available, JSON parsing fails, or invalid arguments
 * 
 * @see cJSON_Parse(), cJSON_GetObjectItemCaseSensitive()
 * 
 * Expected JSON structure:
 * @code
 * {
 *   "_links": {
 *     "deploymentBase": {
 *       "href": "https://hawkbit.example.com/.../deploymentBase/..."
 *     }
 *   }
 * }
 * @endcode
 */
RetStatus hawkbit_has_update(const char *json_text, char *href_out, size_t href_len); 

/**
 * @brief Performs an HTTP GET request to the HawkBit server with authentication.
 * 
 * This function uses libcurl to send an authenticated GET request to the specified URL.
 * It sets up the necessary headers including the GatewayToken for authentication,
 * configures SSL certificate verification, and stores the response data in the 
 * provided buffer structure.
 * 
 * @param url     The complete URL to send the GET request to (HawkBit API endpoint)
 * @param token   The GatewayToken used for authentication with the HawkBit server
 * @param out     Pointer to a buffer structure where the HTTP response body will be stored
 * 
 * @return RetStatus  STATUS_OK if the request was successful and HTTP status code is 200,
 *                    STATUS_NOK if curl initialization fails, request fails, or HTTP error occurs
 * 
 * @see curl_easy_init(), curl_easy_perform(), write_cb()
 * 
 * @internal The function performs the following steps:
 *           1. Initializes libcurl globally
 *           2. Creates an easy handle
 *           3. Sets Authorization header with GatewayToken
 *           4. Configures URL, headers, write callback, and CA certificate
 *           5. Executes the HTTP request
 *           6. Checks the HTTP response code (expects 200 OK)
 *           7. Cleans up curl resources
 */
RetStatus hawkbit_get(const char *url, const char *token, struct buf *out);

/**
 * @brief Parses HawkBit deployment JSON response to extract artifact information.
 * 
 * This function parses a JSON response from the HawkBit server containing deployment
 * details and extracts key information about the first software artifact to be deployed.
 * It navigates through the JSON structure (deployment -> chunks -> artifacts)
 * to retrieve the filename, SHA256 hash, file size, and download URL.
 * 
 * The expected JSON structure follows the HawkBit API format:
 * @code
 * {
 *   "deployment": {
 *     "chunks": [
 *       {
 *         "artifacts": [
 *           {
 *             "filename": "example.raucb",
 *             "hashes": {
 *               "sha256": "abc123def456..."
 *             },
 *             "size": 1048576,
 *             "_links": {
 *               "download-http": {
 *                 "href": "https://hawkbit.example.com/.../download"
 *               }
 *             }
 *           }
 *         ]
 *       }
 *     ]
 *   }
 * }
 * @endcode
 * 
 * @param response  JSON string received from HawkBit containing deployment information
 * @param info      Pointer to an artifact_info structure where extracted data will be stored:
 *                  - filename: Name of the update file
 *                  - sha256: SHA256 hash for integrity verification
 *                  - size: File size in bytes
 *                  - download_url: HTTP URL to download the artifact
 * 
 * @return RetStatus  STATUS_OK if parsing was successful and all required fields were extracted,
 *                    STATUS_NOK if JSON parsing fails, required fields are missing, or 
 *                    data types don't match expectations
 * 
 * @see cJSON_Parse(), cJSON_GetObjectItemCaseSensitive(), cJSON_GetArrayItem()
 * 
 */
RetStatus hawkbit_parse_deployment(char* response, struct artifact_info* info); 

/**
 * @brief Downloads a file from HawkBit server and saves it to the local filesystem.
 * 
 * This function performs an authenticated HTTP GET request to download the update 
 * bundle from the HawkBit server. The downloaded content is written directly to a 
 * file at the specified destination path using a callback function.
 * 
 * The function handles authentication via GatewayToken, verifies SSL certificates,
 * and checks the HTTP response code to ensure successful download.
 * 
 * @param url         The complete URL of the update to download
 * @param token       The GatewayToken used for authentication with the HawkBit server
 * @param dest_path   The local file path where the downloaded update will be saved
 * 
 * @return RetStatus  STATUS_OK if the file was downloaded successfully and HTTP status is 200,
 *                    STATUS_NOK if file creation fails, curl initialization fails, 
 *                    download fails, or HTTP error occurs
 * 
 * @warning Ensure that the directory path in dest_path exists before calling this function,
 *          as fopen() will fail if parent directories don't exist.
 * 
 * @see curl_easy_init(), curl_easy_perform(), write_file_cb()
 * 
 * @internal The function performs the following steps:
 *           1. Opens destination file in binary write mode
 *           2. Initializes libcurl globally and creates easy handle
 *           3. Sets Authorization header with GatewayToken
 *           4. Configures URL, headers, file write callback, and CA certificate
 *           5. Executes the HTTP download request
 *           6. Retrieves and validates HTTP response code (expects 200 OK)
 *           7. Cleans up curl resources and closes the file
 */
RetStatus hawkbit_download(const char *url, const char *token, const char *dest_path);

/**
 * @brief Sends a JSON feedback message to the HawkBit server via HTTP POST.
 * 
 * This function serializes a cJSON object into a JSON string and sends it as the body
 * of an HTTP POST request to the specified HawkBit API endpoint. It handles authentication
 * using a GatewayToken and sets the appropriate Content-Type header.
 * 
 * This is typically used to report deployment status (e.g., "proceeding", "finished", "error")
 * back to the HawkBit management server after processing a deployment action.
 * 
 * @param url       The complete URL of the HawkBit feedback endpoint
 * @param token     The GatewayToken for authenticating the request
 * @param json_body Pointer to a cJSON object containing the feedback data. 
 *                  The object must be valid and contain the required fields for the specific 
 *                  feedback type (e.g., status, execution status).
 * 
 * @return RetStatus  STATUS_OK if the request was sent successfully and the server responded 
 *                    with HTTP 200 (OK) or 204 (No Content),
 *                    STATUS_NOK if curl initialization fails, JSON serialization fails, 
 *                    the request fails, or the server returns an error code.
 * 
 * @see cJSON_PrintUnformatted(), curl_easy_perform()
 */

RetStatus hawkbit_send_feedback(const char *url, const char *token, cJSON* json_body); 

/**
 * @brief Constructs a standard HawkBit feedback JSON structure.
 * 
 * This function creates a cJSON object formatted according to the HawkBit API 
 * requirements for sending deployment status updates. The resulting JSON structure 
 * nests the execution status and the final result (finished status) within a 
 * "status" object.
 * 
 * The generated JSON structure looks like this:
 * @code
 * {
 *   "status": {
 *     "execution": "<execution_value>",
 *     "result": {
 *       "finished": "<finished_value>"
 *     }
 *   }
 * }
 * @endcode
 * 
 * Common values for parameters:
 * - execution: "proceeding", "closed", "canceled"
 * - finished: "success", "failure", "none"
 * 
 * @param execution   String describing the current execution state (e.g., "proceeding")
 * @param finished    String describing the final result state (e.g., "success")
 * @param object      Pointer to a cJSON pointer where the newly created JSON object will be stored.
 *                    The caller is responsible for freeing this object using cJSON_Delete() when done.
 * 
 * @return RetStatus  STATUS_OK if the JSON structure was successfully created,
 *                    STATUS_NOK if memory allocation fails for any of the nested objects
 * 
 * @see cJSON_CreateObject(), cJSON_AddStringToObject(), hawkbit_send_feedback()
 * 
 */
RetStatus hawkbit_build_feedback_json(const char *execution, const char *finished, cJSON **object); 

/**
 * @brief Extracts the numeric action ID from a HawkBit deployment HREF URL.
 * 
 * This function parses a given URL string (typically the 'href' field from a 
 * deploymentBase link) to retrieve the unique numerical identifier of the 
 * deployment action. It uses a formatted scan to skip the protocol, domain, 
 * and path segments until it finds the final numeric ID.
 * 
 * Expected URL format:
 * https://<host>/<tenant>/controller/v1/<controller_id>/deploymentBase/<action_id>
 * 
 * @param href      The complete URL string containing the action ID at the end
 * @param action_id Pointer to a long integer where the extracted action ID will be stored
 * 
 * @return RetStatus  STATUS_OK if the action ID was successfully extracted,
 *                    STATUS_NOK if the URL format is invalid or no numeric ID is found
 * 
 * @see hawkbit_has_update(), sscanf()
 * 
 */
RetStatus hawkbit_extract_action_id(const char *href, long *action_id);

RetStatus hawkbit_has_cancel(const char *json_text, char *href_out, size_t href_len);





#endif // HAWKBIT_H