#ifndef RAUC_DBUS_H
#define RAUC_DBUS_H

#include <systemd/sd-bus.h>

/**
 * @brief Retrieves a string property from the RAUC D-Bus interface.
 * 
 * This function acts as a helper to query specific properties exposed by the 
 * RAUC service (de.pengutronix.rauc) via the system D-Bus. It specifically targets 
 * the "de.pengutronix.rauc.Installer" interface at the root object path "/".
 * 
 * 
 * @param bus       Pointer to an initialized and connected sd_bus instance
 * @param name      The name of the property to retrieve (e.g., "Compatible")
 * @param RetValue  Pointer to a char* where the retrieved string will be stored.
 *                  The caller is responsible for freeing this memory using free().
 * 
 * @return int      Negative errno-style error code on failure, or 0 on success.
 *  
 * @see sd_bus_get_property_string(), sd_bus_free()
 * 
 */
int print_property(sd_bus *bus, const char *name, char **RetValue); 

/**
 * @brief Registers D-Bus signal handlers to monitor RAUC installation progress.
 * 
 * This function sets up asynchronous listeners for specific D-Bus signals emitted 
 * by the RAUC service. It allows the application to react to installation events 
 * (such as completion) and property changes (such as operation status updates) 
 * without constantly polling the service.
 * 
 * The following signals are monitored:
 * 1. "Completed": Emitted by de.pengutronix.rauc.Installer when an installation finishes.
 *    Handled by the on_Completed() callback.
 * 2. "PropertiesChanged": Emitted by org.freedesktop.DBus.Properties when RAUC properties 
 *    (like "Operation" or "Progress") change. Handled by the on_props_changed() callback.
 * 
 * @param bus  Pointer to an initialized and connected sd_bus instance
 * 
 * @return int 0 on success, or a negative errno-style error code if one of the 
 *             signal matches fails to register.
 * 
 * @see sd_bus_match_signal(), on_Completed(), on_props_changed()
 * 
 */
int rauc_dbus_watch_install(sd_bus *bus);

/**
 * @brief Initiates a software installation via the RAUC D-Bus interface.
 * 
 * This function sends a synchronous method call to the RAUC service to start 
 * installing a bundle from the specified local path. It also resets the global 
 * installation context structure to ensure a clean state before the new operation begins.
 * 
 * The installation process is asynchronous on the RAUC side, but this call blocks 
 * until the request is accepted by the service. Progress and completion should be 
 * monitored via D-Bus signals (see rauc_dbus_watch_install).
 * 
 * @param bus   Pointer to an initialized and connected sd_bus instance
 * @param path  Absolute local filesystem path to the RAUC bundle file (.raucb) to install
 * 
 * @return int  0 on success (request accepted), or a negative errno-style error code 
 *              if the D-Bus call fails (e.g., service unavailable, invalid path, permission denied).
 * 
 * @see sd_bus_call_method(), rauc_dbus_watch_install(), on_Completed()
 * 
 */
int rauc_dbus_install_bundle(sd_bus *bus, const char *path);

/**
 * @brief Blocks execution until the current RAUC installation process is complete.
 * 
 * This function enters a synchronous waiting loop that processes D-Bus events 
 * until the global installation context indicates that the operation is done. 
 * It internally calls sd_bus_process() to dispatch incoming signals (such as 
 * "Completed" or "PropertiesChanged") and updates the global state accordingly.
 * 
 * @param bus     Pointer to an initialized and connected sd_bus instance
 * @param result  Pointer to an integer where the final installation result code will be stored.
 *                Typically, 0 indicates success, while non-zero values indicate specific errors.
 * 
 * @return int    0 on success (installation finished), or a negative errno-style error code 
 *                if a D-Bus processing error occurs during the wait.
 * 
 * @see sd_bus_process(), sd_bus_wait(), rauc_dbus_watch_install()
 * 
 */
int rauc_dbus_wait_install_done(sd_bus *bus, int *result);


#endif // RAUC_DBUS_H