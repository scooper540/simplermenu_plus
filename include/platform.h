#ifdef POWKIDDY
#define SYS_MAX_BRIGHTNESS "/sys/class/backlight/owl_backlight/max_brightness"
#define SYS_CURRENT_BRIGHTNESS "/sys/class/backlight/owl_backlight/brightness"
#define SYS_BACKLIGHT_POWER "/sys/class/backlight/owl_backlight/bl_power"

// Battery and CPU (standard Linux sysfs paths)
#define SYS_BATTERY_STATUS "/sys/class/power_supply/battery/status"
// Charger plugged on the USB / DC input: 1 = plugged (ATC2603C PMIC)
#define SYS_CHARGER_USB_ONLINE "/sys/class/power_supply/atc260x-usb/online"
#define SYS_CHARGER_WALL_ONLINE "/sys/class/power_supply/atc260x-wall/online"
#define SYS_CPU_GOVERNOR "/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor"
#define SYS_CPU_AVAILABLE_GOVERNORS "/sys/devices/system/cpu/cpu0/cpufreq/scaling_available_governors"

#endif
