#include <stdio.h> 
#include <string.h> 
#include <stdint.h>
#include "rauc_dbus.h"

static struct ctx { int done; int result; } g_install_ctx;


int print_property(sd_bus *bus, const char *name, char **RetValue) {

    return sd_bus_get_property_string(bus, "de.pengutronix.rauc", "/", "de.pengutronix.rauc.Installer", name, NULL, RetValue);

}

/**
 * @brief D-Bus signal handler for the RAUC "Completed" signal.
 * 
 * This callback is triggered automatically by the systemd D-Bus library when the 
 * RAUC service emits the "Completed" signal, indicating that an installation process 
 * has finished (either successfully or with an error).
 * 
 * It extracts the integer result code from the signal message and updates the 
 * provided context structure to notify the waiting thread that the operation is done.
 * 
 * @param m         Pointer to the incoming D-Bus signal message containing the result code
 * @param userdata  Pointer to user-defined data (expected to be a struct ctx*) passed during signal registration
 * @param err       Pointer to an sd_bus_error object for reporting errors (unused in this implementation)
 * 
 * @return int      0 on success, or a negative errno-style error code if reading the message fails.
 *                  Returning an error here may cause libsystemd to log a warning.
 * 
 * @see sd_bus_message_read(), rauc_dbus_watch_install(), rauc_dbus_wait_install_done()
 * 
 */
static int on_Completed(sd_bus_message *m, void *userdata, sd_bus_error *err)
{
    (void)err;
    struct ctx *c = userdata;
    int r = sd_bus_message_read(m, "i", &c->result);
    if (r < 0) return r;
    printf("Completed: %d\n", c->result);
    c->done = 1;
    return 0;
}


/**
 * @brief D-Bus signal handler for RAUC property changes, specifically monitoring installation progress.
 * 
 * This callback is triggered when the RAUC service emits the "PropertiesChanged" signal.
 * It parses the complex D-Bus message structure to extract updates for specific properties.
 * Currently, it focuses on the "Progress" property to provide real-time feedback on the 
 * installation status (percentage, description, and nesting depth).
 * 
 * @param m           Pointer to the incoming D-Bus signal message
 * @param userdata    Pointer to user-defined data (unused in this implementation, can be NULL)
 * @param ret_error   Pointer to an sd_bus_error object for reporting errors (unused here)
 * 
 * @return int        0 on success, or a negative errno-style error code if message parsing fails.
 * 
 * @see sd_bus_message_enter_container(), sd_bus_message_read(), rauc_dbus_watch_install()
 * 
 */

static int on_props_changed(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {

    (void)userdata;
    (void)ret_error;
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

int rauc_dbus_watch_install(sd_bus *bus)
{
    int ret = 0;

    /* Match to the signal Completed */
    ret = sd_bus_match_signal(bus, NULL, "de.pengutronix.rauc", "/", "de.pengutronix.rauc.Installer", "Completed", (void*)on_Completed, &g_install_ctx);
    if (ret < 0)
    {
        printf("error while matching the signal Completed \n");
        return ret;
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
        return ret;
    }
    else
    {
        printf("PropertiesChanged signal matched successfully ! \n");
    }

    return ret;
}

int rauc_dbus_install_bundle(sd_bus *bus, const char *path)
{
    g_install_ctx = (struct ctx){0};
    return sd_bus_call_method(bus, "de.pengutronix.rauc", "/", "de.pengutronix.rauc.Installer",
                               "InstallBundle", NULL, NULL, "sa{sv}", path, 0);
}

int rauc_dbus_wait_install_done(sd_bus *bus, int *result)
{
    int ret = 0; 
    while(!g_install_ctx.done)
    {
        ret = sd_bus_process(bus, NULL);
        if (ret == 0)
        {
            sd_bus_wait(bus, UINT64_MAX);
        }
        if (ret < 0) return ret;
        if (ret > 0) continue; 

    }
    *result = g_install_ctx.result; 
    return 0; 
}