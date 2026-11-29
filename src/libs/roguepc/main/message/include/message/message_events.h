#pragma once

/**
 * @file message_events.h
 * @brief Payload structs of message events shared between modules.
 */

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct world_query_result;

/**
 * @brief Payload of MSG_EVENT_HIT: one projectile hit on an object.
 *
 * Original: damage_event
 */
struct damage_event
{
    uint16_t projectileMsgId;                 /* +0x00 message id of the projectile */
    uint16_t senderTargetMsgId;               /* +0x02 message id of the firing craft */
    uint16_t weaponClass;                     /* +0x04 */
    uint16_t damageAmount;                    /* +0x06 */
    struct world_query_result *impactOrigin;  /* +0x08 impact point query, may be NULL */
};
_Static_assert(sizeof(struct damage_event) == 12, "damage_event must be 12 bytes");
_Static_assert(offsetof(struct damage_event, projectileMsgId) == 0x00, "damage_event.projectileMsgId at +0x00");
_Static_assert(offsetof(struct damage_event, senderTargetMsgId) == 0x02, "damage_event.senderTargetMsgId at +0x02");
_Static_assert(offsetof(struct damage_event, weaponClass) == 0x04, "damage_event.weaponClass at +0x04");
_Static_assert(offsetof(struct damage_event, damageAmount) == 0x06, "damage_event.damageAmount at +0x06");
_Static_assert(offsetof(struct damage_event, impactOrigin) == 0x08, "damage_event.impactOrigin at +0x08");

#ifdef __cplusplus
}
#endif
