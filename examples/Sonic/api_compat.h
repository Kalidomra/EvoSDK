#ifndef EVO_SMS_API_COMPAT_H
#define EVO_SMS_API_COMPAT_H
#include "evo_api.h"

/* Local ROMs need only the original v2 table, ending at asset_cache_install.
   Firmware advertising raw SMS installs also supplies the HTTPS veneer. */
#define SMS_API_REQUIRED_SIZE (offsetof(EvoAPI_t,asset_cache_install) + \
                              sizeof(((EvoAPI_t *)0)->asset_cache_install))
static inline bool sms_api_is_compatible(const EvoAPI_t *api)
{
    return api && api->magic==EVO_API_MAGIC && api->version==EVO_API_VERSION &&
           api->struct_size>=SMS_API_REQUIRED_SIZE;
}
static inline bool sms_api_can_fetch_rom(const EvoAPI_t *api)
{
    return (api->flags & EVO_API_FLAG_RAW_SMS_ROM) != 0u && api->https_fetch_rom != NULL;
}
#endif
