// ============================================================
//  Coin Hopper Controller — Arduino Nano
//  SSR control pin : D3 (HIGH = hopper ON)
//  Pulse input pin : D2 (interrupt, INPUT_PULLUP, active LOW)
//  Serial          : 9600 baud
//
//  Serial Commands:
//    D<n>   — Dispense exactly n coins  (e.g. "D10")
//    S      — Stop immediately
//    C      — Query current coin count
//    R      — Reset coin count to 0
// ============================================================

#define SSR_PIN       3    // Digital pin driving the SSR
#define PULSE_PIN     2    // Coin pulse input (hardware interrupt INT0)

// --- Tuning ---------------------------------------------------
#define DEBOUNCE_MS   30   // Pulse debounce time in milliseconds
#define TIMEOUT_MS  3000   // Stop hopper if no pulse for this long (jam guard)

// --- State ----------------------------------------------------
volatile unsigned long lastPulseTime = 0;
volatile uint32_t      coinCount     = 0;

uint32_t targetCoins    = 0;
uint32_t lastPrinted    = 0;   // tracks last count we printed
bool     hopperRunning  = false;

// =============================================================
void onPulse() {
  unsigned long now = millis();
  if ((now - lastPulseTime) >= DEBOUNCE_MS) {
    coinCount++;
    lastPulseTime = now;
  }
}

// =============================================================
void setup() {
  pinMode(SSR_PIN,   OUTPUT);
  digitalWrite(SSR_PIN, LOW);          // hopper OFF at boot

  pinMode(PULSE_PIN, INPUT_PULLUP);    // common GND, active-LOW pulse
  attachInterrupt(digitalPinToInterrupt(PULSE_PIN), onPulse, FALLING);

  Serial.begin(9600);
  Serial.println(F("=== Coin Hopper Ready ==="));
  Serial.println(F("Commands: D<n>=Dispense  S=Stop  C=Count  R=Reset"));
}

// =============================================================
void startHopper(uint32_t target) {
  coinCount      = 0;
  lastPrinted    = 0;
  targetCoins    = target;
  hopperRunning  = true;
  lastPulseTime  = millis();
  digitalWrite(SSR_PIN, HIGH);
  Serial.print(F("[HOPPER ON] Target: "));
  Serial.println(target);
  Serial.println(F("Dispensed | Remaining"));
  Serial.println(F("---------------------"));
}

void stopHopper(const char* reason) {
  digitalWrite(SSR_PIN, LOW);
  hopperRunning = false;
  Serial.println(F("---------------------"));
  Serial.print(F("[HOPPER OFF] "));
  Serial.println(reason);
  Serial.print(F("Total dispensed: "));
  Serial.print(coinCount);
  Serial.print(F(" / "));
  Serial.println(targetCoins);
}

// =============================================================
void processSerial() {
  if (!Serial.available()) return;

  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd.length() == 0) return;

  char first = toupper(cmd.charAt(0));

  if (first == 'D') {
    uint32_t n = (uint32_t)cmd.substring(1).toInt();
    if (n == 0) {
      Serial.println(F("[ERROR] Invalid count. Use D<n> e.g. D10"));
      return;
    }
    if (hopperRunning) stopHopper("Override");
    startHopper(n);

  } else if (first == 'S') {
    if (hopperRunning) stopHopper("Manual stop");
    else Serial.println(F("[INFO] Hopper already stopped."));

  } else if (first == 'C') {
    Serial.print(F("[COUNT] Coins so far: "));
    Serial.println(coinCount);

  } else if (first == 'R') {
    noInterrupts();
    coinCount = 0;
    interrupts();
    lastPrinted = 0;
    Serial.println(F("[RESET] Coin count cleared."));

  } else {
    Serial.println(F("[ERROR] Unknown command. Use D<n>, S, C, or R"));
  }
}

// =============================================================
void loop() {
  processSerial();

  if (!hopperRunning) return;

  noInterrupts();
  uint32_t      count     = coinCount;
  unsigned long lastPulse = lastPulseTime;
  interrupts();

  // --- Print live count whenever a new coin is detected ---
  if (count != lastPrinted) {
    lastPrinted = count;
    uint32_t remaining = (count <= targetCoins) ? (targetCoins - count) : 0;
    Serial.print(F("  "));
    Serial.print(count);
    Serial.print(F("        | "));
    Serial.println(remaining);
  }

  // --- Target reached ---
  if (count >= targetCoins) {
    stopHopper("Target reached");
    return;
  }

  // --- Jam / stall guard ---
  if ((millis() - lastPulse) > TIMEOUT_MS) {
    stopHopper("TIMEOUT (jam?)");
    Serial.println(F("[WARNING] Check hopper for jam or empty magazine."));
  }
}
