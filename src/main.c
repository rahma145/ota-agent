#include <systemd/sd-bus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include <sys/stat.h>
#include <time.h>
#include <stdint.h>
#include "hawkbit.h"
#include "utilities.h"
#include "state.h"
#include "rauc_dbus.h"


#define HREF_LEN 512
#define REBOOT_DELAY_SECONDS 60

struct ctx { int done; int result; };

static int on_Completed(sd_bus_message *m, void *userdata, sd_bus_error *err)
{
    struct ctx *c = userdata;
    int r = sd_bus_message_read(m, "i", &c->result);
    if (r < 0) return r;
    printf("Completed: %d\n", c->result);
    c->done = 1;
    return 0;
}

static int on_props_changed(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {


    int ret = 0; 

    const char *interface = NULL; 
    const char *property_name = NULL;
    int progress_value = 0; 
    const char *progress_str = NULL;
    int depth = 0; 
    sd_bus_message_read(m, "s", &interface);
    if (strcmp(interface, "de.pengutronix.rauc.Installer") == 0)
    {
        printf("Properties changed for interface: %s\n", interface);
        /* Handle the property change event here */

        // enter the array of changed properties
        ret = sd_bus_message_enter_container(m, 'a', "{sv}");
        if (ret < 0) {
            printf("Failed to enter container: %s\n", strerror(-ret));
            return ret;
        }
        while((ret = sd_bus_message_enter_container(m, 'e', "sv")) > 0){

            // read the property name
            ret = sd_bus_message_read(m,"s", &property_name);
            if (ret < 0) {
                printf("Failed to read property name: %s\n", strerror(-ret));
                return ret;
            }
            if (strcmp(property_name, "Progress") == 0)
            {
                // enter the variant container
                ret = sd_bus_message_enter_container(m, 'v', "(isi)"); 
                if (ret < 0) {
                    printf("Failed to enter variant container: %s\n", strerror(-ret));
                    return ret;
                }
                // read the struct values
                ret = sd_bus_message_read(m, "(isi)", &progress_value, &progress_str, &depth);
                if (ret < 0) {
                    printf("Failed to read struct value: %s\n", strerror(-ret));
                    return ret;
                }
                printf("Progress = %d%% (%s)\n", progress_value, progress_str);

                // exit the variant container
                ret = sd_bus_message_exit_container(m);
                if (ret < 0) {
                    printf("Failed to exit variant container: %s\n", strerror(-ret));
                    return ret;
                }

            }
            else
            {
                //skip the variant container for other properties
                ret = sd_bus_message_skip(m, "v");  
                if (ret < 0) {
                    printf("Failed to skip variant container: %s\n", strerror(-ret));
                    return ret;
                }
            }
            //exit the pair container
            ret = sd_bus_message_exit_container(m);
            if (ret < 0) {
                printf("Failed to exit the pair container: %s\n", strerror(-ret));
                return ret;
            }
        }
        // exit the array container
        ret = sd_bus_message_exit_container(m);
        if (ret < 0) {
            printf("Failed to exit array container: %s\n", strerror(-ret));
            return ret;
        }
    }

    return 0;
}



int main(int argc, char *argv[])
{
    RetStatus status = STATUS_NOK; 
    if (argc == 4)
    {

        struct ctx ctx = {0}; // Initialize the context
        int ret = 0; 

        sd_bus *bus = NULL; 
        sd_bus_message *message = NULL; 
        char *RetValue = NULL;

        struct buf response = {0}; 
        char href[HREF_LEN]; 

        State current_state = STATE_IDLE;


        struct buf response2 = {0};
        struct artifact_info info = {0}; 
        struct stat st;
        cJSON* FeedBackObject = NULL; 
        char feedback_url[200]; 
        long action_id = 0; 
        char controller_id[100]; 
        
        int running = 1; 

        /*************** DBUS *******************************/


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
            return status; 
        }
        else
        {
            printf("BootSlot = %s \n", RetValue);
        }

        /* Read Operation Property */
        ret = print_property(bus, "Operation", &RetValue);
        if (ret < 0)
        {
            printf("error while getting Operation property \n"); 
            status = STATUS_NOK; 
            return status; 
        }
        else
        {
            printf("Operation = %s \n", RetValue);
        }

        /* Read Compatible Property */
        ret = print_property(bus, "Compatible", &RetValue);
        if (ret < 0)
        {
            printf("error while getting Compatible property \n"); 
            status = STATUS_NOK; 
            return status; 
        }
        else
        {
            printf("Compatible = %s \n", RetValue);
        }

        /* Match to the signal Completed */
        ret = sd_bus_match_signal(bus, NULL, "de.pengutronix.rauc", "/", "de.pengutronix.rauc.Installer", "Completed", (void*)on_Completed, &ctx);
        if (ret < 0)
        {
            printf("error while matching the signal Completed \n");
            status = STATUS_NOK; 
            return status; 
        }   
        else
        {
            printf("Completed signal matched successfully ! \n");
        }

        /* Match to the signal PropertiesChanged */
        ret = sd_bus_match_signal(bus, NULL, "de.pengutronix.rauc", "/", "org.freedesktop.DBus.Properties", "PropertiesChanged", (void*)on_props_changed, NULL);
        if (ret < 0)
        {
            printf("error while matching the signal PropertiesChanged \n");
            status = STATUS_NOK; 
            return status; 
        }
        else
        {
            printf("PropertiesChanged signal matched successfully ! \n");
        }

        /** STATE MACHINE  **/

        int compteur_poll_NOK = 0; 

        while(running)
        {

            switch(current_state)
            {
                case STATE_IDLE : 
                    printf("executing STATE_IDLE \n"); 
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
                            printf("Poll OK \n"); 
                            compteur_poll_NOK = 0;
                            status = hawkbit_has_update(response.data, href, HREF_LEN);
                            if (status == STATUS_OK)
                            {
                                printf("Update OK \n"); 
                                current_state = STATE_UPDATE_AVAILABLE; 
                            }
                            else
                            {
                                printf("No update currently \n"); 
                                current_state = STATE_NO_UPDATE; 
                            }

                        }
                        else
                        {
                            printf("Poll NOK \n"); 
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
                    printf("executing STATE_UPDATE_AVAILABLE \n"); 
                    status = hawkbit_get(href, argv[3], &response2);
                    if (status == STATUS_OK)
                    {
                        printf("hawkbit get OK \n"); 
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
                        printf("hawkbit get NOK \n"); 
                        current_state = STATE_ERROR; 
                    }
                    break; 
                case STATE_DOWNLOADING: 
                    printf("executing STATE_DOWNLOADING \n"); 
                    status = hawkbit_download(info.download_url, argv[3], "/data/update.raucb");
                    if (status == STATUS_OK)
                    {
                        printf("Download OK \n"); 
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
                                printf("extracting action id OK with action_id = %ld \n", action_id); 

                                snprintf(feedback_url, sizeof(feedback_url), "%s/%s/controller/v1/%s/deploymentBase/%ld/feedback", argv[1], argv[2], controller_id, action_id);
                                current_state = STATE_VALIDATING; 

                            }
                            
                        }
                        else
                        {
                            printf("file does not exist or size NOK \n"); 
                            current_state = STATE_ERROR; 
                        }
                    }
                    else
                    {
                        printf("Download NOK \n"); 
                        current_state = STATE_ERROR; 
                    }
                    break; 
                case STATE_VALIDATING: 
                {
                    printf("executing STATE_VALIDATING \n"); 
                    char sha256[65]; 
                    status = calculate_sha256("/data/update.raucb", sha256);
                    if (status == STATUS_OK)
                    {
                        printf("calculating sha256 OK \n"); 
                        if ((strcmp(sha256, info.sha256)) == 0)
                        {
                            printf("sha256 OK \n"); 
                            current_state = STATE_INSTALLING; 
                        }
                        else
                        {
                            printf("sha256 NOK \n"); 
                            current_state = STATE_ERROR; 
                            printf("building feedback json with finished = failure \n"); 
                            status = hawkbit_build_feedback_json("closed", "failure", &FeedBackObject);
                            if (status == STATUS_OK)
                            {
                                status = hawkbit_send_feedback(feedback_url, argv[3], FeedBackObject); 
                                if (status == STATUS_NOK)
                                {
                                    printf("error sending feedback for sha256 error \n"); 
                                }
                            }
                            else
                            {
                                printf("error building the json object for sha256 feedback \n"); 
                            }
                        }
                    }
                    else
                    {
                        printf("executing sha256 NOK \n"); 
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
                    printf("executing STATE_INSTALLING \n"); 
                    ret = sd_bus_call_method(bus, "de.pengutronix.rauc", "/", "de.pengutronix.rauc.Installer", "InstallBundle", NULL, &message, "sa{sv}", "/data/update.raucb", 0);
                    if (ret < 0)
                    {
                        printf("error while calling InstallBundle method \n");
                        current_state = STATE_ERROR; 
                    }
                    else
                    {
                        printf("InstallBundle method called successfully ! \n");
                        while(!ctx.done)
                        {
                            ret = sd_bus_process(bus, NULL);
                            if (ret == 0)
                            {
                                sd_bus_wait(bus, UINT64_MAX);
                            }
                            if (ret < 0) break;
                            if (ret > 0) continue; 

                        }
                        if(ctx.result == 0)
                        {
                            printf("building feedback json with finished = success \n"); 
                            current_state = STATE_REBOOT_PENDING; 
                            status = hawkbit_build_feedback_json("closed", "success", &FeedBackObject);
                            if(status == STATUS_OK)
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
                                printf("error building the success feedback \n"); 
                                
                            }

                        }
                        else
                        {
                            current_state = STATE_ERROR; 
                            printf("building feedback json with finished = failure \n"); 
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

    }
    else
    {
        printf("Wrong arguments ! \n"); 
        status = STATUS_NOK; 
    }

    return status; 
}
