#include <systemd/sd-bus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include <sys/stat.h>
#include <time.h>
#include <stdint.h>
#include <unistd.h>
#include "hawkbit.h"
#include "utilities.h"
#include "state.h"
#include "rauc_dbus.h"


#define HREF_LEN 512
#define REBOOT_DELAY_SECONDS 60
#define MAX_CONTROLLER_ID_LEN 100
#define MAX_FEEDBACK_URL_LEN 200



int main(int argc, char *argv[])
{
    RetStatus status = STATUS_NOK; 
    if (argc == 4)
    {

        int result = 0;
        int ret = 0; 

        sd_bus *bus = NULL; 
        char *RetValue = NULL;

        struct buf response = {0}; 
        char href[HREF_LEN]; 

        State current_state = STATE_IDLE;


        struct buf response2 = {0};
        struct artifact_info info = {0}; 
        struct stat st;
        cJSON* FeedBackObject = NULL; 
        char feedback_url[MAX_FEEDBACK_URL_LEN]; 
        long action_id = 0; 
        char controller_id[MAX_CONTROLLER_ID_LEN]; 
        
        int running = 1; 

        printf ("/*************************************** DBUS Connecting and properties reading ***************************************/ \n"); 


        //Connexion to the system dbus
        ret = sd_bus_open_system(&bus); 
        if (ret < 0)
        {
            printf("error while connecting to the dbus system \n"); 
            status = STATUS_NOK;
            return status;  
        }
        else
        {
            printf("Connected to the system dbus successfully ! \n"); 
        }

        /* Read BootSlot Property */
        ret = print_property(bus, "BootSlot", &RetValue);
        if (ret < 0)
        {
            printf("error while getting BootSlot property \n"); 
            status = STATUS_NOK; 
            free(RetValue);
            return status; 
        }
        else
        {
            printf("==== BootSlot = %s ==== \n", RetValue);
            free(RetValue);
            RetValue = NULL;
        }

        /* Read Operation Property */
        ret = print_property(bus, "Operation", &RetValue);
        if (ret < 0)
        {
            printf("error while getting Operation property \n"); 
            status = STATUS_NOK; 
            free(RetValue);
            return status; 
        }
        else
        {
            printf("==== Operation = %s ==== \n", RetValue);
            free(RetValue);
            RetValue = NULL;
        }

        /* Read Compatible Property */
        ret = print_property(bus, "Compatible", &RetValue);
        if (ret < 0)
        {
            printf("error while getting Compatible property \n"); 
            status = STATUS_NOK; 
            free(RetValue);
            return status; 
        }
        else
        {
            printf("==== Compatible = %s ==== \n", RetValue);
            free(RetValue);
            RetValue = NULL;
        }

        ret = rauc_dbus_watch_install(bus);
        if (ret < 0)
        {
            printf("error while setting up the RAUC install watch \n");
            status = STATUS_NOK;
            return status;
        }

        printf("/*************************************** Starting State Machine for update installing ***************************************/ \n");

        int compteur_poll_NOK = 0; 

        while(running)
        {

            switch(current_state)
            {
                case STATE_IDLE : 
                    printf("==== IDLE ==== \n"); 
                    // preparing the controller_id
                    status = get_controller_id(controller_id, sizeof(controller_id)); 
                    if(status == STATUS_NOK)
                    {
                        current_state = STATE_ERROR; 
                        printf("error while getting the controller id \n"); 
                    }
                    else
                    {
                        printf("controller_id = %s \n", controller_id); 
                        status = hawkbit_poll(argv[1], argv[2], controller_id, argv[3], &response); 
                        if (status == STATUS_OK)
                        {
                            printf("Polling Server OK \n"); 
                            compteur_poll_NOK = 0;
                            status = hawkbit_has_cancel(response.data, href, HREF_LEN); 
                            if (status == STATUS_OK)
                            {
                                // extract action_id
                                status = hawkbit_extract_action_id(href, &action_id);
                                if (status != STATUS_OK)
                                {
                                    printf("error extracting the action id ! \n");
                                    current_state = STATE_ERROR;
                                }
                                else
                                {
                                    printf("extracting action id OK : action_id = %ld \n", action_id); 

                                    snprintf(feedback_url, sizeof(feedback_url), "%s/%s/controller/v1/%s/cancelAction/%ld/feedback", argv[1], argv[2], controller_id, action_id);
                                    status = hawkbit_build_feedback_json("closed", "success", &FeedBackObject);
                                    if(status == STATUS_OK)
                                    {
                                        status = hawkbit_send_feedback(feedback_url, argv[3], FeedBackObject); 
                                        if (status == STATUS_OK)
                                        {
                                            printf("Sending feedback OK \n"); 
                                            current_state = STATE_IDLE; 
                                        }
                                        else
                                        {
                                            printf("Sending feedback NOK \n"); 
                                            current_state = STATE_ERROR; 
                                        }
                                    }
                                    else
                                    {
                                        printf("error building the success feedback \n"); 
                                        current_state = STATE_ERROR; 
                                    }
                                    
                                }
                                if(FeedBackObject)
                                {
                                    cJSON_Delete(FeedBackObject); 
                                    FeedBackObject = NULL; 
                                }
                            }
                            else
                            {
                                status = hawkbit_has_update(response.data, href, HREF_LEN);
                                if (status == STATUS_OK)
                                {
                                    printf("Server has new Update \n"); 
                                    current_state = STATE_UPDATE_AVAILABLE; 
                                }
                                else
                                {
                                    printf("No update currently \n"); 
                                    current_state = STATE_NO_UPDATE; 
                                }
                            }
                        }
                        else
                        {
                            printf("Polling Server NOK \n"); 
                            if (compteur_poll_NOK >= 5) current_state = STATE_ERROR; 
                            else {
                                compteur_poll_NOK++; 
                                if (response.data)
                                {
                                    memset(response.data, 0,response.len); 
                                }
                                response.len = 0; 
                                current_state = STATE_IDLE; 
                                sleep(10); 
                            }
                        }
                    }

                    break ; 
                case STATE_UPDATE_AVAILABLE: 
                    printf("==== UPDATE_AVAILABLE ==== \n"); 
                    status = hawkbit_get(href, argv[3], &response2);
                    if (status == STATUS_OK)
                    {
                        printf("Getting Server response OK \n"); 
                        status = hawkbit_parse_deployment(response2.data, &info);
                        if (status == STATUS_OK)
                        {
                            printf("parsing deployment OK \n"); 
                            current_state = STATE_DOWNLOADING; 
                        }
                        else
                        {
                            printf("parsing deployment NOK \n"); 
                            current_state = STATE_ERROR; 
                        }
                    }
                    else
                    {
                        printf("Getting Server response NOK \n"); 
                        current_state = STATE_ERROR; 
                    }
                    break; 
                case STATE_DOWNLOADING: 
                    printf("==== DOWNLOADING ==== \n"); 
                    status = hawkbit_download(info.download_url, argv[3], "/data/update.raucb");
                    if (status == STATUS_OK)
                    {
                        printf("Downloading the new update OK \n"); 
                        if (stat("/data/update.raucb", &st) == 0 && st.st_size == info.size) {
                            printf("file exist and size OK \n"); 

                            // extract action_id
                            status = hawkbit_extract_action_id(href, &action_id);
                            if (status != STATUS_OK)
                            {
                                printf("error extracting the action id ! \n");
                                current_state = STATE_ERROR;
                            }
                            else
                            {
                                printf("extracting action id OK : action_id = %ld \n", action_id); 

                                snprintf(feedback_url, sizeof(feedback_url), "%s/%s/controller/v1/%s/deploymentBase/%ld/feedback", argv[1], argv[2], controller_id, action_id);
                                current_state = STATE_VALIDATING; 

                            }
                            
                        }
                        else
                        {
                            printf("update file does not exist or size NOK \n"); 
                            current_state = STATE_ERROR; 
                        }
                    }
                    else
                    {
                        printf("Downloading the new update NOK \n"); 
                        current_state = STATE_ERROR; 
                    }
                    break; 
                case STATE_VALIDATING: 
                {
                    printf("==== VALIDATING ==== \n"); 
                    char sha256[65]; 
                    status = calculate_sha256("/data/update.raucb", sha256);
                    if (status == STATUS_OK)
                    {
                        printf("Calculating sha256 OK \n"); 
                        if ((strcmp(sha256, info.sha256)) == 0)
                        {
                            printf("sha256 OK \n"); 
                            current_state = STATE_INSTALLING; 
                        }
                        else
                        {
                            printf("sha256 NOK \n"); 
                            current_state = STATE_ERROR; 
                            printf("Building feedback json with finished = failure \n"); 
                            status = hawkbit_build_feedback_json("closed", "failure", &FeedBackObject);
                            if (status == STATUS_OK)
                            {
                                status = hawkbit_send_feedback(feedback_url, argv[3], FeedBackObject); 
                                if (status == STATUS_NOK)
                                {
                                    printf("error while sending feedback for sha256 error \n"); 
                                }
                            }
                            else
                            {
                                printf("error while building the json object for sha256 feedback \n"); 
                            }
                        }
                    }
                    else
                    {
                        printf("Executing sha256 NOK \n"); 
                        current_state = STATE_ERROR; 
                    }
                    if(FeedBackObject)
                    {
                        cJSON_Delete(FeedBackObject); 
                        FeedBackObject = NULL; 
                    }

                    break; 
                }
                case STATE_INSTALLING: 
                    /* Install the bundle */
                    printf("==== INSTALLING ==== \n"); 
                    ret = rauc_dbus_install_bundle(bus, "/data/update.raucb");
                    if (ret < 0)
                    {
                        printf("error while calling InstallBundle method \n");
                        current_state = STATE_ERROR; 
                    }
                    else
                    {
                        ret = rauc_dbus_wait_install_done(bus, &result);
                        if (ret < 0)
                        {
                            printf("error while waiting for the install to complete \n");
                            result = 1;  // No information received -> error
                        }

                        if(result == 0)
                        {
                            printf("Building feedback json with finished = success \n"); 
                            current_state = STATE_REBOOT_PENDING; 
                            status = hawkbit_build_feedback_json("closed", "success", &FeedBackObject);
                            if(status == STATUS_OK)
                            {
                                status = hawkbit_send_feedback(feedback_url, argv[3], FeedBackObject); 
                                if (status == STATUS_OK)
                                {
                                    printf("Sending feedback OK \n"); 
                                }
                                else
                                {
                                    printf("Sending feedback NOK \n"); 
                                }
                            }
                            else
                            {
                                printf("error building the success feedback \n"); 
                            }
                        }
                        else
                        {
                            current_state = STATE_ERROR; 
                            printf("Building feedback json with finished = failure \n"); 
                            status = hawkbit_build_feedback_json("closed", "failure", &FeedBackObject);
                            if (status == STATUS_OK)
                            {
                                status = hawkbit_send_feedback(feedback_url, argv[3], FeedBackObject); 
                                if (status == STATUS_OK)
                                {
                                    printf("sending feedback OK \n"); 
                                }
                                else
                                {
                                    printf("sending feedback NOK \n"); 
                                }
                            }
                            else
                            {
                                printf("error building the json object \n"); 
                            }
                        }

                    }
                    if(FeedBackObject)
                    {
                        cJSON_Delete(FeedBackObject); 
                        FeedBackObject = NULL; 
                    }
                    break; 
                case STATE_REBOOT_PENDING : 
                    {
                        uint64_t usec = (uint64_t)time(NULL) * 1000000ULL + (uint64_t)REBOOT_DELAY_SECONDS * 1000000ULL;
                        ret = sd_bus_call_method(bus, "org.freedesktop.login1", "/org/freedesktop/login1",
                            "org.freedesktop.login1.Manager", "SetWallMessage", NULL, NULL,
                            "sb", "Mise à jour appliquée, reboot dans 60s. Pour annuler : shutdown -c", 1);
                        if (ret < 0) {
                            printf("error while calling SetWallMessage \n");
                            current_state = STATE_ERROR;
                            break;
                        }
                        
                        ret = sd_bus_call_method(bus, "org.freedesktop.login1", "/org/freedesktop/login1",
                                            "org.freedesktop.login1.Manager", "ScheduleShutdown", NULL, NULL,
                                            "st", "reboot", usec);
                        if (ret < 0) {
                            printf("error while calling ScheduleShutdown \n");
                            current_state = STATE_ERROR;
                            break;
                        }
                        /* We deliberately don't force status = STATUS_OK here: if sending the
                        feedback failed in STATE_INSTALLING, we want this run to surface as
                        failed, since hawkBit may still consider this deployment active and
                        re-offer it on the next poll. */
                        running = 0;

                    }
                    break; 
                case STATE_NO_UPDATE:
                    printf("No update available, exiting cleanly \n");
                    status = STATUS_OK; 
                    running = 0;
                    break;
                case STATE_ERROR : 
                    printf ("ERROR STATE ! \n"); 
                    status = STATUS_NOK; 
                    running = 0; 
                    break; 
                default: 
                    break; 
            }

        }

        sd_bus_unref(bus);
    }
    else
    {
        printf("Wrong arguments ! \n"); 
        status = STATUS_NOK; 
    }

    return status; 
}
