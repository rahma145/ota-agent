#ifndef RAUC_DBUS_H
#define RAUC_DBUS_H

#include <systemd/sd-bus.h>

int print_property(sd_bus *bus, const char *name, char **RetValue); 
int rauc_dbus_watch_install(sd_bus *bus);
int rauc_dbus_install_bundle(sd_bus *bus, const char *path);
int rauc_dbus_wait_install_done(sd_bus *bus, int *result);


#endif // RAUC_DBUS_H