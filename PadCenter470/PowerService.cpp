// An opt-in launchd Mach service for the 470 board governor.
// No command strings, arguments, user-controlled files or persistent preferences.
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/sysctl.h>
#include <cerrno>
#include "Core.hpp"
#include "ClientIdentity.h"

static int apply(uid_t uid,xpc_object_t msg,int &actual) {
    struct stat console{};
    auto value=xpc_dictionary_get_value(msg,"mode");
    if (!value || xpc_get_type(value)!=XPC_TYPE_INT64 || xpc_dictionary_get_count(msg)!=1)
        return EINVAL;
    int64_t requested=xpc_int64_get_value(value);
    if (stat("/dev/console",&console) || !pad::authorized(uid,console.st_uid,requested))
        return EPERM;
    constexpr auto name="kern.tb710fu_power_mode";
    int mode=(int)requested;
    if (sysctlbyname(name,nullptr,nullptr,&mode,sizeof(mode))) return errno;
    size_t len=sizeof(actual);
    if (sysctlbyname(name,&actual,&len,nullptr,0)) return errno;
    return (len==sizeof(actual) && actual==mode)?0:EIO;
}
int main() {
    if (geteuid()!=0) return 77;
    auto queue=dispatch_get_main_queue();
    auto listener=xpc_connection_create_mach_service("local.unixnu470.padpower",queue,
                                                      XPC_CONNECTION_MACH_SERVICE_LISTENER);
    if (!listener || xpc_connection_set_peer_code_signing_requirement(listener,kClientRequirement)) return 78;
    xpc_connection_set_event_handler(listener,^(xpc_object_t event) {
        if (xpc_get_type(event)!=XPC_TYPE_CONNECTION) return;
        xpc_connection_t client=(xpc_connection_t)event;
        xpc_connection_set_target_queue(client,dispatch_get_main_queue());
        xpc_connection_set_event_handler(client,^(xpc_object_t msg) {
            if (xpc_get_type(msg)!=XPC_TYPE_DICTIONARY) return;
            auto reply=xpc_dictionary_create_reply(msg);
            if (!reply) return;
            int actual=-1;
            int rc=apply(xpc_connection_get_euid(client),msg,actual);
            xpc_dictionary_set_int64(reply,"error",rc);
            xpc_dictionary_set_int64(reply,"actual",actual);
            xpc_connection_send_message(client,reply);
            xpc_release(reply);
        });
        xpc_connection_resume(client);
    });
    xpc_connection_resume(listener);
    dispatch_main();
}
