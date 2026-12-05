#include <Arduino.h>
#include "SSD1306Wire.h"
#include <Sparkfun_APDS9301_Library.h>

SSD1306Wire display(0x3c, 5, 4);
APDS9301 apds;

#define PIN_METER_MODE 13
#define PIN_LEFT 14
#define PIN_RIGHT 12
#define ISO_CONSTANT 100
#define CAL_CONSTANT 2.5
#define MAX_IDLE 5000

long idleTimer = 0;
double currentEV = 0.0;
double isoEV = 0.0;

int pinMeterMode = HIGH;
int pinLeft = HIGH;
int pinRight = HIGH;

enum DisplayState
{
  DisplayMain,
  DisplayAperture,
  DisplayExposure,
  DisplayIso,
  DisplayPriority
};

enum PriorityMode {
  AperturePriority,
  ExposurePriority
};

long isos[] = {25, 50, 100, 200, 400, 800, 1600};
double apertures[] = {1.4, 2.0, 2.8, 4.0, 5.6, 8.0, 11.0, 16.0, 22.0, 32.0};
double exposures[] = {1/1000.0, 1/500.0, 1/250.0, 1/125.0, 1/60.0, 1/30.0, 1/15.0, 1/8.0, 1/4.0, 1/2.0, 1.0, 2.0, 4.0};

int isoLength = sizeof(isos) / sizeof(isos[0]);
int apertureLength = sizeof(apertures) / sizeof(apertures[0]);
int exposureLength = sizeof(exposures) / sizeof(exposures[0]);

String exposuresFriendly[] = {"1/1000", "1/500", "1/250", "1/125", "1/60", "1/30", "1/15", "1/8", "1/4", "1/2", "1", "2", "4"};

PriorityMode priorityMode = AperturePriority;
int isoIndex = 2;
int apertureIndex = 7;
int exposureIndex = 3;

DisplayState displayState = DisplayMain;

int calcApertureIndex = 0;
int calcExposureIndex = 0;

void setupButtons()
{
  pinMode(PIN_METER_MODE, INPUT_PULLUP);
  pinMode(PIN_LEFT, INPUT_PULLUP);
  pinMode(PIN_RIGHT, INPUT_PULLUP);
}

void setupDisplay()
{
  display.init();
  display.setContrast(255);
  display.clear();
  display.setLogBuffer(5, 30);
}

void setupLuxSensor()
{
  if (apds.begin(0x39))
  {
    display.println("Error with lux sensor");
    while (1)
      ;
  }
}

void updateEV()
{
  double lux = apds.readLuxLevel();
  currentEV = log2l(lux * ISO_CONSTANT / CAL_CONSTANT);
  isoEV = currentEV + log2l(isos[isoIndex] / ISO_CONSTANT);
}

int calculateAperture() {
  double exposure = exposures[exposureIndex];
  double hardAperture = sqrtl(exposure * pow(2.0, isoEV));
  int softApertureIndex = 0;
  for (int i = 0; i < apertureLength - 1; i++) {
    if (apertures[i] < hardAperture) {
      softApertureIndex = i;
    }
  }
  return softApertureIndex;
}

int calculateExposure() {
  double aperture = apertures[apertureIndex];
  double hardExposure = (aperture * aperture) / pow(2.0, isoEV);
  int softExposureIndex = 0;
  for (int i = 0; i < exposureLength - 1; i++) {
    if (exposures[i] < hardExposure) {
      softExposureIndex = i;
    }
  }
  return softExposureIndex;
}

void setDisplayState() {
  // there is certainly a better way to do this
  switch (displayState) {
    case DisplayMain: {
      displayState = DisplayAperture;
      return;
    }
    case DisplayAperture: {
      displayState = DisplayExposure;
      return;
    }
    case DisplayExposure: {
      displayState = DisplayIso;
      return;
    }
    case DisplayIso: {
      displayState = DisplayPriority;
      return;
    }
    case DisplayPriority: {
      displayState = DisplayAperture;
      return;
    }
  }
}

void setPinLeft() {
  switch (displayState) {
    case DisplayAperture: {
      apertureIndex = (apertureIndex + apertureLength - 1) % apertureLength;
      return;
    }
    case DisplayExposure: {
      exposureIndex = (exposureIndex + exposureLength - 1) % exposureLength;
      return;
    }
    case DisplayIso: {
      isoIndex = (isoIndex + isoLength - 1) % isoLength;
      return;
    }
    case DisplayPriority: {
      priorityMode = priorityMode == AperturePriority ? ExposurePriority : AperturePriority;
      return;
    }
  }
}

void setPinRight() {
  switch (displayState) {
    case DisplayAperture: {
      apertureIndex = (apertureIndex + 1) % apertureLength;
      return;
    }
    case DisplayExposure: {
      exposureIndex = (exposureIndex + 1) % exposureLength;
      return;
    }
    case DisplayIso: {
      isoIndex = (isoIndex + 1) % isoLength;
      return;
    }
    case DisplayPriority: {
      priorityMode = priorityMode == AperturePriority ? ExposurePriority : AperturePriority;
      return;
    }
  }
}

void drawDisplayState() {
  display.cls();
  switch (displayState) {
    case DisplayMain: {
      int exposureToDisplay = exposureIndex;
      int apertureToDisplay = apertureIndex;
      String modeToDisplay = "";
      if (priorityMode == AperturePriority) {
        modeToDisplay = "AP";
        exposureToDisplay = calculateExposure();

      } else if (priorityMode == ExposurePriority) {
        modeToDisplay = "EX";
        apertureToDisplay = calculateAperture();
      }
      display.print(modeToDisplay);
      display.print(" ");
      display.print(currentEV);
      display.println("EV");
      display.print(isos[isoIndex]);
      display.println("ISO");
      display.println("Exposure: " + exposuresFriendly[exposureToDisplay] + "s");
      display.print("Aperture: f/");
      display.println(apertures[apertureToDisplay]);
      break;
    }
    case DisplayAperture: {
      display.print("Aperture: f/");
      display.println(apertures[apertureIndex]);
      break;
    }
    case DisplayExposure: {
      display.print("Exp: ");
      display.println(exposuresFriendly[exposureIndex]);
      break;
    }
    case DisplayIso: {
      display.print("ISO: ");
      display.println(isos[isoIndex]);
      break;
    }
    case DisplayPriority: {
      display.print("Priority: ");
      display.println(priorityMode == AperturePriority ? "Aperture" : "Exposure");
      break;
    }
  }
  
  display.display();
}

bool readButtons() {
  // look for rising edge - button release
  int nextPinMeterMode = digitalRead(PIN_METER_MODE);
  int nextPinLeft = digitalRead(PIN_LEFT);
  int nextPinRight = digitalRead(PIN_RIGHT);
  bool buttonPressed = false;

  if (pinMeterMode == LOW && nextPinMeterMode == HIGH) {
    setDisplayState();
    buttonPressed = true;
  } else if(pinLeft == LOW && nextPinLeft == HIGH) {
    setPinLeft();
    buttonPressed = true;
  } else if (pinRight == LOW && nextPinRight == HIGH) {
    setPinRight();
    buttonPressed = true;
  }

  pinMeterMode = nextPinMeterMode;
  pinLeft = nextPinLeft;
  pinRight = nextPinRight;

  return buttonPressed;
}

void setup()
{
  setupButtons();
  setupDisplay();
  setupLuxSensor();
  drawDisplayState();
}

void loop()
{
  bool buttonPressed = readButtons();
  bool displayNeedsUpdate = false;
  if (buttonPressed) {
    idleTimer = millis();
    displayNeedsUpdate = true;
  }
  long timeSinceIdle = millis() - idleTimer;
  if (timeSinceIdle > MAX_IDLE) {
    idleTimer = millis();
    displayState = DisplayMain;
    displayNeedsUpdate = true;
  }
  if (displayState == DisplayMain) {
    updateEV();
  }
  if (displayNeedsUpdate) {
    drawDisplayState();
  }
}