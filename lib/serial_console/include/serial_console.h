#pragma once
/*
 * serial_console.h – Befehle über den seriellen Monitor (nur zum Testen)
 *
 * Owner: Person A
 * Befehle (mit Enter abschicken, "help" zeigt alle):
 *   wlan aus | an    WLAN von Hand trennen / wieder verbinden
 *   wlan sparen max | min   Stromsparmodus (max = mehr Funkzeit für Bluetooth)
 *   bt pairing       wie Taster KEY1: WLAN kurz aus, Smartphone kann koppeln
 *   bt trennen       Smartphone trennen
 *   bt sichtbar      Bluetooth wieder sichtbar machen
 *   wifi <Name>      WLAN-Name merken (Leerzeichen im Namen erlaubt)
 *   pass <Passwort>  Passwort setzen und beides im Flash speichern
 *   pass             ohne Passwort: offenes WLAN
 *   status           Zustand, gespeicherte SSID, freier Speicher
 *   evt <name>       Ereignis von Hand auslösen, z. B. evt bt_connected
 *   restart          Neustart
 */

/* Als Erstes in setup(), nach Serial.begin(). */
void serial_console_init(void);

/* Aus loop() aufrufen. Liest, was im seriellen Puffer liegt, blockiert nie. */
void serial_console_update(void);

/*
 * Statt Serial.printf() für alle Meldungen verwenden: Eine angefangene
 * Eingabe wird nicht überschrieben, sondern unter der Meldung neu angezeigt.
 * Aus jedem Task aufrufbar (nicht aus Interrupts). Höchstens 255 Zeichen.
 */
void console_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
