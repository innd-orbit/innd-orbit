// =====================================================================
//  INND Orbit Controller: ATmega328 (16 МГц) + V-USB + энкодер + RGB
//  Компьютер видит устройство как клавиатуру + мультимедийные кнопки.
//
//  РЕЖИМ ГРОМКОСТИ (кольцо - цвет радуги):
//    поворот        -> громкость + / -
//    короткое нажатие -> звук вкл/выкл (кольцо тускнеет)
//  РЕЖИМ ИГРЫ (кольцо "дышит" синим #4DA6FF, цвет INND Orbit):
//    поворот        -> стрелки -> / <-
//    короткое нажатие -> пробел
//  ДОЛГОЕ НАЖАТИЕ (3 с, кольцо постепенно белеет) -> переключить режим
//  Громкость ускоряется: медленно крутишь - по 1 шагу (точно), быстро - до 5 шагов за щелчок
//  ИГРА INND Orbit (Chrome, кнопка "Подключить") сама красит кольцо
//  через служебный канал (Report ID 3). Нет данных 2 с -> кольцо снова своё.
//
//  Подключение:
//    D+  -> 47 Ом -> ножка 4  (PD2)
//    D-  -> 47 Ом -> ножка 6  (PD4), 1,5 кОм на +5 В
//    Энкодер A -> ножка 23 (PC0), B -> ножка 24 (PC1), C -> GND
//    Кнопка энкодера -> ножка 25 (PC2) и GND
//    Светодиод-индикатор -> ножка 14 (PB0) -> резистор -> GND (необязательно)
//    RGB (общий анод на +5 В, катоды через резисторы):
//      R -> ножка 12 (PD6), G -> ножка 11 (PD5), B -> ножка 5 (PD3)
//
//  ВАЖНО: delay() и millis() здесь НЕ работают. Только _delay_ms().
//  ВАЖНО: в usbconfig.h должно стоять USB_CFG_HID_REPORT_DESCRIPTOR_LENGTH 85
//          и USB_CFG_IMPLEMENT_FN_WRITE 1
// =====================================================================

extern "C" {
#include <usbdrv.h>
}
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>

// ---------- Настройки ----------
#define STEPS_PER_CLICK   4   // импульсов энкодера на один щелчок
#define INVERT_DIRECTION  0   // 1 = поменять направление
// Игровой режим: сколько переходов энкодера на одно нажатие стрелки.
//   1 = каждый переход (самая высокая чувствительность, для энкодера, который "пропускает")
//   4 = один щелчок = одно нажатие (для нормального энкодера; тогда в игре поставь STEPS_PER_REV = 20)
#define GAME_TRANSITIONS_PER_KEY 2   // 2 = полщелчка: точнее, чем щелчок, и быстрый прокрут не тормозит (в игре STEPS_PER_REV = 40)
#define LONG_PRESS_TICKS  46875 // 3 с (1 тик = 64 мкс): столько держать кнопку, чтобы сменить режим
#define HOLD_SHOW_TICKS   7813  // с 0,5 с удержания кольцо начинает белеть: видно, что режим вот-вот сменится

// Мультимедийные коды (Consumer Page)
#define CC_VOL_UP    0xE9
#define CC_VOL_DOWN  0xEA
#define CC_MUTE      0xE2
// Коды клавиатуры
#define KB_RIGHT     0x4F
#define KB_LEFT      0x50
#define KB_SPACE     0x2C
#define KB_D         0x07     // запасная "вправо": чередуется со стрелкой, чтобы не тратить время на отпускание
#define KB_A         0x04     // запасная "влево"

#define MODE_VOLUME 0
#define MODE_GAME   1
#define START_MODE MODE_GAME   // в каком режиме включается коробочка (MODE_GAME или MODE_VOLUME)
static uint8_t mode = START_MODE;

// ---------- Описание: клавиатура (ID 1) + мультимедиа (ID 2) + цвет кольца (ID 3) ----------
extern "C" const char usbHidReportDescriptor[85] PROGMEM = {
  // --- Клавиатура, Report ID 1: [1][модификаторы][клавиша] ---
  0x05, 0x01,        // Usage Page (Generic Desktop)
  0x09, 0x06,        // Usage (Keyboard)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x01,        //   Report ID (1)
  0x05, 0x07,        //   Usage Page (Keyboard)
  0x19, 0xE0,        //   Usage Minimum (Left Ctrl)
  0x29, 0xE7,        //   Usage Maximum (Right GUI)
  0x15, 0x00,        //   Logical Minimum (0)
  0x25, 0x01,        //   Logical Maximum (1)
  0x75, 0x01,        //   Report Size (1)
  0x95, 0x08,        //   Report Count (8)
  0x81, 0x02,        //   Input (Data, Var, Abs)
  0x95, 0x01,        //   Report Count (1)
  0x75, 0x08,        //   Report Size (8)
  0x25, 0x65,        //   Logical Maximum (101)
  0x19, 0x00,        //   Usage Minimum (0)
  0x29, 0x65,        //   Usage Maximum (101)
  0x81, 0x00,        //   Input (Data, Array)
  0xC0,              // End Collection
  // --- Мультимедиа, Report ID 2: [2][код low][код high] ---
  0x05, 0x0C,        // Usage Page (Consumer)
  0x09, 0x01,        // Usage (Consumer Control)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x02,        //   Report ID (2)
  0x15, 0x00,        //   Logical Minimum (0)
  0x26, 0xFF, 0x03,  //   Logical Maximum (0x3FF)
  0x19, 0x00,        //   Usage Minimum (0)
  0x2A, 0xFF, 0x03,  //   Usage Maximum (0x3FF)
  0x75, 0x10,        //   Report Size (16)
  0x95, 0x01,        //   Report Count (1)
  0x81, 0x00,        //   Input (Data, Array)
  0xC0,              // End Collection
  // --- Цвет кольца от компьютера, Report ID 3: [3][R][G][B] ---
  0x06, 0x00, 0xFF,  // Usage Page (Vendor 0xFF00)
  0x09, 0x01,        // Usage (1)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x03,        //   Report ID (3)
  0x15, 0x00,        //   Logical Minimum (0)
  0x26, 0xFF, 0x00,  //   Logical Maximum (255)
  0x75, 0x08,        //   Report Size (8)
  0x95, 0x03,        //   Report Count (3)
  0x09, 0x01,        //   Usage (1)
  0x91, 0x02,        //   Output (Data, Var, Abs)
  0xC0               // End Collection
};

static uchar reportBuf[3];
static uchar idleRate = 0;

// Цвет от компьютера
static uchar   hostBuf[4];
static uint8_t hostPos = 0, hostLen = 0;
static uint8_t hostActive = 0;
static uint32_t hostTime = 0;
static uint32_t nowTicks();
static void applyHostColor(uint8_t r, uint8_t g, uint8_t b);

extern "C" usbMsgLen_t usbFunctionSetup(uchar data[8]) {
  usbRequest_t *rq = (usbRequest_t *)data;
  if ((rq->bmRequestType & USBRQ_TYPE_MASK) == USBRQ_TYPE_CLASS) {
    if (rq->bRequest == USBRQ_HID_GET_REPORT) {
      reportBuf[0] = rq->wValue.bytes[0] ? rq->wValue.bytes[0] : 1;
      reportBuf[1] = 0; reportBuf[2] = 0;
      usbMsgPtr = (usbMsgPtr_t)reportBuf;
      return sizeof(reportBuf);
    } else if (rq->bRequest == USBRQ_HID_GET_IDLE) {
      usbMsgPtr = (usbMsgPtr_t)&idleRate;
      return 1;
    } else if (rq->bRequest == USBRQ_HID_SET_IDLE) {
      idleRate = rq->wValue.bytes[1];
    } else if (rq->bRequest == USBRQ_HID_SET_REPORT) {
      hostPos = 0;
      hostLen = rq->wLength.word > sizeof(hostBuf) ? sizeof(hostBuf) : rq->wLength.word;
      return USB_NO_MSG;                // данные придут в usbFunctionWrite
    }
  }
  return 0;
}

// Компьютер прислал данные (SET_REPORT): [3][R][G][B]
extern "C" uchar usbFunctionWrite(uchar *data, uchar len) {
  for (uchar i = 0; i < len && hostPos < hostLen; i++) hostBuf[hostPos++] = data[i];
  if (hostPos < hostLen) return 0;      // ждём ещё
  if (hostLen == 4 && hostBuf[0] == 3) applyHostColor(hostBuf[1], hostBuf[2], hostBuf[3]);
  return 1;                             // всё получено
}

// ---------- Отправка ----------
static uint8_t lastReportId = 1;

static void sendConsumer(uint16_t usage) {
  reportBuf[0] = 2;
  reportBuf[1] = usage & 0xFF;
  reportBuf[2] = usage >> 8;
  lastReportId = 2;
  usbSetInterrupt(reportBuf, 3);
}

static void sendKeyboard(uint8_t key) {
  reportBuf[0] = 1;
  reportBuf[1] = 0;      // без модификаторов
  reportBuf[2] = key;
  lastReportId = 1;
  usbSetInterrupt(reportBuf, 3);
}

static void sendRelease() {
  reportBuf[0] = lastReportId;
  reportBuf[1] = 0;
  reportBuf[2] = 0;
  usbSetInterrupt(reportBuf, 3);
}

static int8_t  pendingSteps = 0;
static uint8_t encPrev = 0;         // энкодер: прошлое состояние A/B
static int8_t  encAcc  = 0;         // переходы до щелчка (громкость)
static int8_t  gameAcc = 0;         // переходы до нажатия (игра)
static uint8_t altKey = 0;          // чередуем стрелку и D/A: каждое новое нажатие видно сразу, без отпускания
static uint8_t pendingMute  = 0;
static uint8_t holdShown    = 0;    // кольцо показывает удержание кнопки
static uint32_t lastClickT  = 0;    // время прошлого щелчка (для ускорения громкости)
static uint8_t pendingSpace = 0;
static uint8_t needRelease  = 0;

static void ledToggle() { PORTB ^= (1 << PB0); }

// ---------- RGB-кольцо ----------
#define PIN_R 6   // ножка 12
#define PIN_G 5   // ножка 11
#define PIN_B 3   // ножка 5
#define HUE_STEP 8

static uint8_t hue = 0;
static uint8_t muted = 0;

static void setRGB(uint8_t r, uint8_t g, uint8_t b) {   // общий анод -> инверсия
  analogWrite(PIN_R, 255 - r);
  analogWrite(PIN_G, 255 - g);
  analogWrite(PIN_B, 255 - b);
}

static void hueToRGB(uint8_t h, uint8_t bright, uint8_t *r, uint8_t *g, uint8_t *b) {
  uint8_t region = h / 43;
  uint8_t rem = (h - region * 43) * 6;
  uint8_t q = 255 - rem, t = rem;
  uint8_t R, G, B;
  switch (region) {
    case 0:  R = 255; G = t;   B = 0;   break;
    case 1:  R = q;   G = 255; B = 0;   break;
    case 2:  R = 0;   G = 255; B = t;   break;
    case 3:  R = 0;   G = q;   B = 255; break;
    case 4:  R = t;   G = 0;   B = 255; break;
    default: R = 255; G = 0;   B = q;   break;
  }
  *r = (uint16_t)R * bright / 255;
  *g = (uint16_t)G * bright / 255;
  *b = (uint16_t)B * bright / 255;
}

static void updateRing() {
  if (holdShown) return;
  if (hostActive) return;              // кольцом управляет игра
  if (mode != MODE_VOLUME) return;     // в игре кольцо обновляет breathe()
  uint8_t r, g, b;
  hueToRGB(hue, muted ? 30 : 255, &r, &g, &b);
  setRGB(r, g, b);
}

// "Дыхание" синим #4DA6FF (77,166,255). Период ~4 с = полный круг Timer1.
static uint8_t lastBreath = 0xFF;
static void breathe() {
  if (holdShown || hostActive) return;
  uint16_t t = TCNT1 >> 7;                       // 0..511
  uint8_t tri = (t < 256) ? t : (511 - t);       // 0..255..0
  uint8_t br = 40 + (uint16_t)tri * 215 / 255;   // 40..255
  if (br == lastBreath) return;
  lastBreath = br;
  setRGB((uint16_t)77 * br / 255, (uint16_t)166 * br / 255, (uint16_t)255 * br / 255);
}

// Часы: тики Timer1 (64 мкс) + переполнения, чтобы считать дольше 4 секунд
static uint16_t lastTcnt = 0, tcntWraps = 0;
static uint32_t nowTicks() {
  uint16_t t = TCNT1;
  if (t < lastTcnt) tcntWraps++;
  lastTcnt = t;
  return ((uint32_t)tcntWraps << 16) | t;
}

static void applyHostColor(uint8_t r, uint8_t g, uint8_t b) {
  hostActive = 1;
  hostTime = nowTicks();
  if (!holdShown) setRGB(r, g, b);
}

static void checkHostTimeout() {
  if (hostActive && (nowTicks() - hostTime) > 31250UL) {   // 2 с без данных
    hostActive = 0;
    lastBreath = 0xFF;
    updateRing();
  }
}

static void toggleMode() {
  mode = (mode == MODE_VOLUME) ? MODE_GAME : MODE_VOLUME;
  pendingSteps = 0;
  gameAcc = 0; encAcc = 0;
  lastBreath = 0xFF;
  updateRing();
  ledToggle();
}

// ---------- Энкодер ----------
static const int8_t encTable[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

static void addStep(int8_t dir) {
  if (INVERT_DIRECTION) dir = -dir;
  uint8_t n = 1;
  if (mode == MODE_VOLUME) {
    hue += dir * HUE_STEP;
    updateRing();
    // чем быстрее крутишь, тем больше шагов громкости за щелчок
    uint32_t t = nowTicks(), dt = t - lastClickT;
    lastClickT = t;
    if (dt < 625)       n = 5;      // < 40 мс между щелчками
    else if (dt < 1250) n = 3;      // < 80 мс
    else if (dt < 2344) n = 2;      // < 150 мс
  }
  while (n--) {
    if (dir > 0 && pendingSteps <  40) pendingSteps++;
    if (dir < 0 && pendingSteps > -40) pendingSteps--;
  }
}

// Щелчок засчитывается, когда энкодер встал в положение покоя (A=1, B=1).
// Направление берём по большинству переходов: даже если пара переходов
// потерялась или задребезжала, щелчок всё равно засчитается правильно.
static void readEncoder() {
  uint8_t cur = PINC & 0x03;
  if (cur == encPrev) return;
  int8_t d = encTable[(encPrev << 2) | cur];
  encPrev = cur;
  if (mode == MODE_GAME) {             // игра: шаг на каждый переход (или на GAME_TRANSITIONS_PER_KEY)
    encAcc = 0;
    gameAcc += d;
    if (gameAcc >= GAME_TRANSITIONS_PER_KEY)       { gameAcc = 0; addStep(+1); }
    else if (gameAcc <= -GAME_TRANSITIONS_PER_KEY) { gameAcc = 0; addStep(-1); }
    return;
  }
  encAcc += d;
  if (cur == 0x03) {                    // положение "щелчок"
    if (encAcc >= 2)       addStep(+1);
    else if (encAcc <= -2) addStep(-1);
    encAcc = 0;
  }
}

// ---------- Кнопка: короткое / долгое нажатие ----------
static uint8_t  btnStable = 1, btnLast = 1, longFired = 0;
static uint16_t btnTime = 0, btnDownTime = 0;

static void shortPress() {
  if (mode == MODE_VOLUME) {
    if (pendingMute < 5) pendingMute++;
    muted = !muted;
    updateRing();
  } else {
    if (pendingSpace < 5) pendingSpace++;
  }
}

static void readButton() {
  uint8_t  raw = (PINC >> PC2) & 1;    // 0 = нажата
  uint16_t now = TCNT1;
  if (raw != btnLast) {
    btnLast = raw;
    btnTime = now;
  } else if (raw != btnStable && (uint16_t)(now - btnTime) > 470) {   // ~30 мс антидребезг
    btnStable = raw;
    if (btnStable == 0) {               // нажали
      btnDownTime = now;
      longFired = 0;
    } else {                            // отпустили
      if (!longFired) shortPress();
      if (holdShown) { holdShown = 0; lastBreath = 0xFF; updateRing(); }
    }
  }
  if (btnStable == 0 && !longFired) {
    uint16_t held = now - btnDownTime;
    if (held > LONG_PRESS_TICKS) {
      longFired = 1;
      holdShown = 0;
      toggleMode();
    } else if (held > HOLD_SHOW_TICKS) {   // кольцо плавно белеет, пока держишь
      holdShown = 1;
      uint8_t k = (uint32_t)(held - HOLD_SHOW_TICKS) * 255 / (LONG_PRESS_TICKS - HOLD_SHOW_TICKS);
      setRGB(k, k, k);
    }
  }
}

// ---------- Старт ----------
void setup() {
  TIMSK0 = 0;                          // выключаем millis(), чтобы не мешал USB

  DDRB |= (1 << PB0);
  for (uint8_t i = 0; i < 2; i++) {
    PORTB |=  (1 << PB0); _delay_ms(150);
    PORTB &= ~(1 << PB0); _delay_ms(150);
  }

  // RGB самотест
  pinMode(PIN_R, OUTPUT);
  pinMode(PIN_G, OUTPUT);
  pinMode(PIN_B, OUTPUT);
  setRGB(255, 0, 0); _delay_ms(400);
  setRGB(0, 255, 0); _delay_ms(400);
  setRGB(0, 0, 255); _delay_ms(400);
  for (uint16_t h = 0; h < 256; h++) {
    uint8_t r, g, b;
    hueToRGB(h, 255, &r, &g, &b);
    setRGB(r, g, b);
    _delay_ms(4);
  }
  hue = 0;
  updateRing();

  DDRC  &= ~((1 << PC0) | (1 << PC1) | (1 << PC2));
  PORTC |=   (1 << PC0) | (1 << PC1) | (1 << PC2);
  encPrev = PINC & 0x03;

  TCCR1A = 0;
  TCCR1B = (1 << CS12) | (1 << CS10);  // 15625 тиков/с
  TIMSK1 = 0;

  cli();
  usbInit();
  usbDeviceDisconnect();
  for (uint8_t i = 0; i < 250; i++) _delay_ms(1);
  usbDeviceConnect();
  sei();
}

// ---------- Главный цикл ----------
void loop() {
  usbPoll();
  readEncoder();
  readButton();
  checkHostTimeout();
  if (mode == MODE_GAME) breathe();

  if (usbInterruptIsReady()) {
    if (needRelease) {
      sendRelease();
      needRelease = 0;
    } else if (pendingMute) {
      sendConsumer(CC_MUTE); pendingMute--; needRelease = 1; ledToggle();
    } else if (pendingSpace) {
      sendKeyboard(KB_SPACE); pendingSpace--; needRelease = 1; ledToggle();
    } else if (pendingSteps != 0) {
      int8_t dir = pendingSteps > 0 ? 1 : -1;
      pendingSteps -= dir;
      if (mode == MODE_VOLUME) {
        sendConsumer(dir > 0 ? CC_VOL_UP : CC_VOL_DOWN);
        needRelease = 1;
      } else {
        // Стрелка и D (или A) по очереди: новая клавиша сама "отпускает" прошлую,
        // так за один опрос уходит один шаг, а не два. Отпускаем, когда шаги кончились.
        if (dir > 0) sendKeyboard(altKey ? KB_D : KB_RIGHT);
        else         sendKeyboard(altKey ? KB_A : KB_LEFT);
        altKey ^= 1;
        needRelease = (pendingSteps == 0);
      }
      ledToggle();
    }
  }
}
