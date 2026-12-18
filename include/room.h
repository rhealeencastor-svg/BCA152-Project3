#pragma once

#if HOME_NODE == 1
#define ROOM_NAME "kitchen"
#elif HOME_NODE == 2
#define ROOM_NAME "bathroom"
#elif HOME_NODE == 3
#define ROOM_NAME "bedroom"
#elif HOME_NODE == 4
#define ROOM_NAME "living_room"
#else
#error Select a Project 3 room in PlatformIO
#endif

#define DEVICE_NAME "wroom-" ROOM_NAME
#define HAS_SERVO (HOME_NODE == 4)
#define SERVO_GPIO 25
#define SERVO_RETURN_MS 3000
