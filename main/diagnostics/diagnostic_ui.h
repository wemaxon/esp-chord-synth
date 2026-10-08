#ifndef DIAGNOSTICS_DIAGNOSTIC_UI_H
#define DIAGNOSTICS_DIAGNOSTIC_UI_H

#ifdef __cplusplus
extern "C" {
#endif

/* Diagnostic mode (MODE held at boot); never returns. Controls page: switch,
 * joystick and wheel state plus joystick calibration (click: capture center,
 * move through full travel, SOUND: save, KEY: reset). MODE toggles a raw
 * microphone input page. */
void diagnostic_ui_run(void);

#ifdef __cplusplus
}
#endif

#endif
