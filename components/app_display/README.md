# app_display

Adapts the BSP panel and optional touch to GSP's display configuration. It owns
application display policy (RGB565, byte order, rotation, TE and render alignment),
not UI behavior.
The public dependency is ESP-GSP; BSP, display-present, LCD and logging are private
implementation dependencies. There is no dependency on `app_buddy` or `main`.

```c
esp_gsp_esp_lcd_config_t display;
esp_err_t err = app_display_init(&display);
/* On ESP_OK, pass &display to esp_gsp_esp_lcd_start with the bundle config. */
```

The CO5300 QSPI panel requires both the refresh window's X origin and width to
be multiples of 4 pixels. `app_display_init()` explicitly sets GSP's
`render_alignment.x_pixels = 4` and `render_alignment.width_pixels = 4` on the
device. Keep both values: GSP defaults to no expansion, and the BSP's area rounder
only handles LVGL. Existing generated applications must apply the same change
to their device display configuration; updating the template does not patch them.

After changing display initialization, verify partial refresh on the physical
panel: repeated counter updates, the celebration animation, and scrolling in
applications that provide it. Check for shifted pixels, corruption and stale
regions. Host simulation and Iris screenshots cannot establish panel alignment;
Iris captures the pixel buffer before the panel transfer.

Call once from boot, before GSP starts; do not call from ISR or concurrently.
Configuration is copied to caller storage only on success. Hardware handles are
borrowed from the singleton BSP and remain alive until reboot. Optional touch
failure yields `ESP_OK` with `display.touch == NULL`; display failure propagates.
The caller owns configuration storage, not hardware handles; do not free those
handles or reinitialize the BSP while GSP uses them. Resolution, pixel clock (Hz),
rotation and TE wiring come from BSP settings. NULL output returns
`ESP_ERR_INVALID_ARG`; missing panel/io returns `ESP_ERR_INVALID_STATE`; other
display initialization errors propagate from the BSP.
Hardware initialization may block using driver timeouts; there is no additional
application deadline. Partial hardware initialization is not rolled back. Keep
Recovery running if UI startup cannot proceed.

Private helpers remain static in the source file. If private headers become
necessary, put them under `private/` and declare only `PRIV_INCLUDE_DIRS`.

## Runtime rotation (v1.1.1, official presenter path)

`app_display_init()` creates one `esp_display_presenter` from the BSP display
target and hands it to GSP through `esp_gsp_esp_lcd_config_t.presenter`
(GSP borrows it; a borrowed presenter replaces the display target).

`app_display_rotate(&ui, degrees)` is the serialized runtime-rotation path for
IMU auto-rotate, following Vibe Mode's `factory_ui_rotate()`:

1. `esp_gsp_esp_lcd_pause()` — stop GSP frames, drain presenter fences;
2. `esp_display_presenter_quiesce()`;
3. `esp_display_presenter_set_rotation(presenter, degrees)` — rotates the
   panel transfer and touch mapping together inside the presenter;
4. `esp_gsp_esp_lcd_resume_paused()` + `esp_gsp_flush()` — full redraw.

It **does not call `bsp_display_set_rotation()`** and leaves the CO5300 MADCTL
and BSP touch transform at rotation 0. GSP maps touch through
`esp_display_presenter_map_point`, so touch follows the same orientation.
Call from the application/display lifecycle task only; `main` owns that loop
and takes targets from `app_orientation`. `degrees` is 0/90/180/270.
Freeing GSP handles or the presenter is never done here.

**Iris screenshots capture the GSP pixel buffer before panel transfer**, so
they always show the logical upright image and cannot prove the physical
touch rotation. Verify auto-rotate by looking at the panel (and tapping both
arrows after rotation); use the `app_orientation` logs to see raw acceleration
and the presenter rotation.

## Brightness (v1.4.0)

`app_display_request_brightness(percent)` is a non-blocking thread-safe inbox:
the GSP slider callback posts the latest preview/commit value (0..100) and
coalesces earlier previews. Only the display lifecycle task calls
`app_display_take_brightness()` and `app_display_set_brightness()`:

1. `esp_gsp_esp_lcd_pause()`;
2. `bsp_display_brightness_set(percent)` (CO5300 register 0x51);
3. `esp_gsp_esp_lcd_resume_paused()` — full redraw;
4. `esp_gsp_flush()`.

The same main loop serializes brightness and orientation pause/resume. Repeated
values equal to the last applied brightness are skipped. Brightness does not
change rotation/touch state; the saved value is applied once after boot via
the same inbox from `main`. `app_display` does not access NVS.
