#ifndef STATE_H
#define STATE_H

/**
 * @brief Represents the current state of the ota-agent update lifecycle.
 * 
 * This enumeration defines the various stages an device goes through during 
 * a software update process, from checking for updates to final installation and
 * error handling.
 */
typedef enum {
    STATE_IDLE = 0, 
    STATE_UPDATE_AVAILABLE,
    STATE_DOWNLOADING,
    STATE_VALIDATING, 
    STATE_INSTALLING, 
    STATE_REBOOT_PENDING,
    STATE_NO_UPDATE,
    STATE_ERROR 

} State; 

#endif //STATE_H