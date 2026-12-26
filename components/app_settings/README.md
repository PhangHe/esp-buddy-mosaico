# app_settings

Tiny NVS-backed preferences store for v1.4.0 settings:

```c
typedef struct {
    uint8_t brightness; /* 20..100, default 80 */
    bool haptics;       /* approval-arrival vibration, default true */
    bool sound;         /* approval-arrival chime, default true */
} app_settings_t;
```

- Namespace `buddy_settings`, keys `brightness`, `haptics`, `sound`
  (u8). Vibe Mode's `vibe_prefs`/`sysmeta` and BLE bonding are never touched.
- `app_settings_start()` loads after `nvs_flash_init()`; missing/corrupt values
  fall back to defaults. If NVS is unavailable the in-memory defaults still
  work and setters return an error that callers log.
- Setters clamp brightness to 20..100, update the RAM snapshot (under a spinlock
  for cross-task reads) and persist. `app_settings_get()` is thread-safe.
- `app_feedback` reads `haptics`/`sound` at approval-cue time; `main` persists
  brightness commits and haptic/sound changes from GSP settings callbacks and
  uses the loaded brightness for the initial display apply.
- No NVS writes on brightness preview (only on slider release); toggles persist
  immediately.
