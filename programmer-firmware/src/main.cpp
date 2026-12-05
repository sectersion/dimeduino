#include <Arduino.h>
#include "config.h"
#include "ch32v003_swio.h"

#define FW_VERSION "0.1.0"

enum LedMode : uint8_t {
  LED_IDLE,
  LED_PREPARING,
  LED_FLASHING,
  LED_READING,
  LED_FAIL,
};

static LedMode g_led = LED_IDLE;

static void led_apply(bool phase) {
  bool ready = false, prog = false, fail = false;

  switch (g_led) {
    case LED_IDLE: ready = true; break;
    case LED_PREPARING: ready = phase; break;
    case LED_FLASHING: prog = phase; break;
    case LED_READING: prog = true; break;
    case LED_FAIL: fail = true; break;
  }

  digitalWrite(PIN_LED_READY, ready);
  digitalWrite(PIN_LED_PROGRESS, prog);
  digitalWrite(PIN_LED_FAIL, fail);
}

static void led_set(LedMode m) {
  g_led = m;
  led_apply(true);
}

static long parseHex(const String &s) {
  char *end = nullptr;
  long v = strtol(s.c_str(), &end, 16);
  if (end == s.c_str()) return -1;
  return v;
}

static bool readRaw(uint8_t *buf, size_t n, uint32_t timeout_ms = 5000) {
  size_t got = 0;
  uint32_t t0 = millis();
  uint32_t lastBlink = 0;
  bool phase = false;

  while (got < n) {
    if (Serial.available()) {
      buf[got++] = (uint8_t)Serial.read();
      t0 = millis();
    } else if (millis() - t0 > timeout_ms) {
      return false;
    } else {
      if (millis() - lastBlink > 125) {
        lastBlink = millis();
        phase = !phase;
        digitalWrite(PIN_LED_READY, phase);
      }
      delay(1);
    }
  }
  return true;
}

static void handleLine(String line) {
  line.trim();
  if (!line.length()) return;

  int sp1 = line.indexOf(' ');
  String cmd = sp1 < 0 ? line : line.substring(0, sp1);
  cmd.toUpperCase();

  if (cmd == "PING") {
    Serial.println("OK PONG");
  } else if (cmd == "INFO") {
    Serial.printf("OK dimeduino-programmer %s swio=%d nrst=%d\n", FW_VERSION, PIN_SWIO, PIN_NRST);
  } else if (cmd == "ID") {
    uint32_t id = 0, esig = 0;
    led_set(LED_PREPARING);
    bool ok = ch32_get_id(&id, &esig);
    led_set(ok ? LED_IDLE : LED_FAIL);
    if (ok) Serial.printf("OK id=%08X\n", id);
    else Serial.println("ERR no-target");
  } else if (cmd == "ERASE") {
    led_set(LED_FLASHING);
    swio_enter_progmode();
    bool ok = ch32_erase_all();
    led_set(ok ? LED_IDLE : LED_FAIL);
    Serial.println(ok ? "OK" : "ERR erase-failed");
  } else if (cmd == "WRITE") {
    int sp2 = line.indexOf(' ', sp1 + 1);
    if (sp1 < 0 || sp2 < 0) {
      Serial.println("ERR syntax WRITE <hexaddr> <hexlen>");
      return;
    }
    long addr = parseHex(line.substring(sp1 + 1, sp2));
    long len = parseHex(line.substring(sp2 + 1));
    if (addr < 0 || len <= 0 || len > 16384) {
      Serial.println("ERR bad-args");
      return;
    }
    uint8_t *buf = (uint8_t *)malloc(len);
    if (!buf) {
      Serial.println("ERR no-mem");
      return;
    }
    Serial.println("READY");
    if (!readRaw(buf, len)) {
      free(buf);
      led_set(LED_FAIL);
      Serial.println("ERR timeout");
      return;
    }
    led_set(LED_FLASHING);
    swio_enter_progmode();
    bool ok = ch32_write_flash((uint32_t)addr, buf, len);
    free(buf);
    led_set(ok ? LED_IDLE : LED_FAIL);
    Serial.println(ok ? "OK" : "ERR write-failed");
  } else if (cmd == "READ") {
    int sp2 = line.indexOf(' ', sp1 + 1);
    if (sp1 < 0 || sp2 < 0) {
      Serial.println("ERR syntax READ <hexaddr> <hexlen>");
      return;
    }
    long addr = parseHex(line.substring(sp1 + 1, sp2));
    long len = parseHex(line.substring(sp2 + 1));
    if (addr < 0 || len <= 0 || len > 16384) {
      Serial.println("ERR bad-args");
      return;
    }
    uint8_t *buf = (uint8_t *)malloc(len);
    if (!buf) {
      Serial.println("ERR no-mem");
      return;
    }
    led_set(LED_READING);
    swio_enter_progmode();
    if (!ch32_read_flash((uint32_t)addr, buf, len)) {
      free(buf);
      led_set(LED_FAIL);
      Serial.println("ERR read-failed");
      return;
    }
    Serial.printf("OK %lX\n", len);
    Serial.write(buf, len);
    Serial.println();
    free(buf);
    led_set(LED_IDLE);
  } else if (cmd == "VERIFY") {
    int sp2 = line.indexOf(' ', sp1 + 1);
    if (sp1 < 0 || sp2 < 0) {
      Serial.println("ERR syntax VERIFY <hexaddr> <hexlen>");
      return;
    }
    long addr = parseHex(line.substring(sp1 + 1, sp2));
    long len = parseHex(line.substring(sp2 + 1));
    if (addr < 0 || len <= 0 || len > 16384) {
      Serial.println("ERR bad-args");
      return;
    }
    uint8_t *exp = (uint8_t *)malloc(len);
    uint8_t *got = (uint8_t *)malloc(len);
    if (!exp || !got) {
      free(exp);
      free(got);
      Serial.println("ERR no-mem");
      return;
    }
    Serial.println("READY");
    if (!readRaw(exp, len)) {
      free(exp);
      free(got);
      led_set(LED_FAIL);
      Serial.println("ERR timeout");
      return;
    }
    led_set(LED_READING);
    swio_enter_progmode();
    if (!ch32_read_flash((uint32_t)addr, got, len)) {
      free(exp);
      free(got);
      led_set(LED_FAIL);
      Serial.println("ERR read-failed");
      return;
    }
    long bad = -1;
    for (long i = 0; i < len; i++) {
      if (exp[i] != got[i]) {
        bad = i;
        break;
      }
    }
    free(exp);
    free(got);
    led_set(bad < 0 ? LED_IDLE : LED_FAIL);
    if (bad < 0) Serial.println("OK MATCH");
    else Serial.printf("OK MISMATCH %lX\n", bad);
  } else if (cmd == "RESET") {
    swio_enter_progmode();
    swio_exit_progmode(true);
    Serial.println("OK");
  } else if (cmd == "GO") {
    swio_exit_progmode(true);
    Serial.println("OK");
  } else if (cmd == "POWER") {
    swio_target_power(line.substring(sp1 + 1).toInt() != 0);
    Serial.println("OK");
  } else {
    Serial.println("ERR unknown-cmd");
  }
}

void setup() {
  pinMode(PIN_LED_READY, OUTPUT);
  pinMode(PIN_LED_PROGRESS, OUTPUT);
  pinMode(PIN_LED_FAIL, OUTPUT);
  led_set(LED_IDLE);
  swio_init();
  Serial.begin(115200);
  delay(300);
  Serial.printf("dimeduino-programmer %s ready\n", FW_VERSION);
}

void loop() {
  static String line;
  static uint32_t lastBlink = 0;
  static bool phase = false;

  if (g_led == LED_PREPARING || g_led == LED_FLASHING) {
    if (millis() - lastBlink > 125) {
      lastBlink = millis();
      phase = !phase;
      led_apply(phase);
    }
  }

  while (Serial.available()) {
    if (g_led == LED_IDLE) led_set(LED_PREPARING);
    char c = (char)Serial.read();
    if (c == '\n') {
      handleLine(line);
      line = "";
    } else if (c != '\r') {
      line += c;
      if (line.length() > 256) line = "";
    }
  }
  delay(1);
}
