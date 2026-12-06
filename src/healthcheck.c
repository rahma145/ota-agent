#include <stdio.h>
#include <stdlib.h>
#include "rauc_dbus.h"
#include "hawkbit.h"

int main()
{
    sd_bus *bus = NULL; 
    int ret = 0; 
    char *RetValue = NULL;

    //Connexion to the system dbus
    ret = sd_bus_open_system(&bus); 
    if (ret < 0)
    {
        printf("error while connecting to the dbus system \n"); 
        return 1; 
    }

    printf("Connected to the system dbus successfully ! \n"); 

    /* Read BootSlot Property */
    ret = print_property(bus, "BootSlot", &RetValue);
    if (ret < 0)
    {
        printf("error while getting BootSlot property -> marking this boot as bad \n"); 
        ret = sd_bus_call_method(bus, "de.pengutronix.rauc", "/", "de.pengutronix.rauc.Installer", "Mark", NULL, NULL, "ss", "bad", "booted");
        if (ret < 0)
        {
            printf("mark-bad failed ! \n"); 
        }
        else
        {
            printf("marked-bad \n"); 
        }
        return 1; 
    }

    printf("BootSlot = %s \n", RetValue);
    free(RetValue);

    ret = sd_bus_call_method(bus, "de.pengutronix.rauc", "/", "de.pengutronix.rauc.Installer", "Mark", NULL, NULL, "ss", "good", "booted");
    if (ret < 0)
    {
        printf("mark-good failed ! \n"); 
        return 1; 
    }

    printf("marked-good \n"); 
    return 0; 
}