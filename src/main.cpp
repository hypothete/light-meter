#include <Arduino.h>
#include "SSD1306Wire.h"
#include <Sparkfun_APDS9301_Library.h>
#include <SPIFFS.h>

SSD1306Wire display(0x3c, 5, 4);
APDS9301 apds;

#define PIN_METER_MODE 13
#define PIN_LEFT 14
#define PIN_RIGHT 12
#define ISO_CONSTANT 100
#define CAL_CONSTANT 250
#define DATA_IDLE 1000

const String isoIndexPath = "/iso.txt";

long idleTimer = 0;
long dataTimer = 0;

double currentEV = 0.0;
double isoEV = 0.0;

int pinMeterMode = HIGH;
int pinLeft = HIGH;
int pinRight = HIGH;

enum DisplayState
{
  DisplayPriority,
  DisplayIso,
  DisplayExposure,
  DisplayAperture,
};

enum PriorityMode
{
  AperturePriority,
  ExposurePriority
};

long isos[] = {25, 50, 100, 200, 400, 800, 1600};
double apertures[] = {1.4, 2.0, 2.8, 4.0, 5.6, 8.0, 11.0, 16.0, 22.0, 32.0};
double exposures[] = {1 / 1000.0, 1 / 500.0, 1 / 250.0, 1 / 125.0, 1 / 60.0, 1 / 30.0, 1 / 15.0, 1 / 8.0, 1 / 4.0, 1 / 2.0, 1.0, 2.0, 4.0};

int isoLength = sizeof(isos) / sizeof(isos[0]);
int apertureLength = sizeof(apertures) / sizeof(apertures[0]);
int exposureLength = sizeof(exposures) / sizeof(exposures[0]);

String exposuresFriendly[] = {"1/1000", "1/500", "1/250", "1/125", "1/60", "1/30", "1/15", "1/8", "1/4", "1/2", "1", "2", "4"};

PriorityMode priorityMode = AperturePriority;
int isoIndex = 2;
int apertureIndex = 7;
int exposureIndex = 3;

DisplayState displayState = DisplayPriority;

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

void setupSPIFFS()
{
  if (!SPIFFS.begin(true))
  {
    display.println("SPIFFS failed");
    while (1)
      ;
  }
}

int readISO()
{
  // default to 100
  if (!SPIFFS.exists(isoIndexPath))
    return 0;

  File file = SPIFFS.open(isoIndexPath, "r");
  if (!file)
    return 0;

  int val = file.parseInt();
  file.close();
  return val;
}

void writeISO(int index)
{
  File file = SPIFFS.open(isoIndexPath, "w");
  file.println(index);
  file.close();
}

void updateEV()
{
  double lux = apds.readLuxLevel();
  currentEV = log2l(lux * ISO_CONSTANT / CAL_CONSTANT);
  isoEV = currentEV + log2l(isos[isoIndex] / ISO_CONSTANT);
}

int calculateAperture()
{
  double exposure = exposures[exposureIndex];
  double hardAperture = sqrtl(exposure * pow(2.0, isoEV));
  int softApertureIndex = 0;
  for (int i = 0; i < apertureLength - 1; i++)
  {
    if (apertures[i] < hardAperture)
    {
      softApertureIndex = i;
    }
  }
  return softApertureIndex;
}

int calculateExposure()
{
  double aperture = apertures[apertureIndex];
  double hardExposure = (aperture * aperture) / pow(2.0, isoEV);
  int softExposureIndex = 0;
  for (int i = 0; i < exposureLength - 1; i++)
  {
    if (exposures[i] < hardExposure)
    {
      softExposureIndex = i;
    }
  }
  return softExposureIndex;
}

void setDisplayState()
{
  // there is certainly a better way to do this
  switch (displayState)
  {
  case DisplayPriority:
  {
    displayState = DisplayIso;
    return;
  }
  case DisplayIso:
  {
    if (priorityMode == AperturePriority)
    {
      displayState = DisplayAperture;
    }
    else if (priorityMode == ExposurePriority)
    {
      displayState = DisplayExposure;
    }
    return;
  }
  case DisplayExposure:
  {
    displayState = DisplayPriority;
    return;
  }
  case DisplayAperture:
  {
    displayState = DisplayPriority;
    return;
  }
  }
}

void setPinLeft()
{
  switch (displayState)
  {
  case DisplayAperture:
  {
    apertureIndex = (apertureIndex + apertureLength - 1) % apertureLength;
    return;
  }
  case DisplayExposure:
  {
    exposureIndex = (exposureIndex + exposureLength - 1) % exposureLength;
    return;
  }
  case DisplayIso:
  {
    isoIndex = (isoIndex + isoLength - 1) % isoLength;
    writeISO(isoIndex);
    return;
  }
  case DisplayPriority:
  {
    priorityMode = priorityMode == AperturePriority ? ExposurePriority : AperturePriority;
    return;
  }
  }
}

void setPinRight()
{
  switch (displayState)
  {
  case DisplayAperture:
  {
    apertureIndex = (apertureIndex + 1) % apertureLength;
    return;
  }
  case DisplayExposure:
  {
    exposureIndex = (exposureIndex + 1) % exposureLength;
    return;
  }
  case DisplayIso:
  {
    isoIndex = (isoIndex + 1) % isoLength;
    writeISO(isoIndex);
    return;
  }
  case DisplayPriority:
  {
    priorityMode = priorityMode == AperturePriority ? ExposurePriority : AperturePriority;
    return;
  }
  }
}

void drawDisplayState()
{
  display.clear();

  int exposureToDisplay = exposureIndex;
  int apertureToDisplay = apertureIndex;

  // EV
  display.drawString(0, 0, String(currentEV) + "EV");

  // Priority
  String priorityString;
  String modeToDisplay;
  if (displayState == DisplayPriority)
  {
    priorityString += "> ";
  }

  if (priorityMode == AperturePriority)
  {
    modeToDisplay = "Aperture";
    exposureToDisplay = calculateExposure();
  }
  else if (priorityMode == ExposurePriority)
  {
    modeToDisplay = "Exposure";
    apertureToDisplay = calculateAperture();
  }

  priorityString += "Priority: " + modeToDisplay;
  display.drawString(0, 13, priorityString);

  // ISO
  String isoString;
  if (displayState == DisplayIso)
  {
    isoString += "> ";
  }
  isoString += String(isos[isoIndex]);
  isoString += "ISO";
  display.drawString(0, 26, isoString);

  // Exposure
  String exposureString;
  if (displayState == DisplayExposure)
  {
    exposureString += "> ";
  }
  exposureString += "Exposure: " + exposuresFriendly[exposureToDisplay] + "s";
  display.drawString(0, 39, exposureString);

  if (priorityMode == AperturePriority)
  {
    display.setColor(INVERSE);
    display.fillRect(0, 39, 128, 13);
  }

  // Aperture
  String apertureString;
  if (displayState == DisplayAperture)
  {
    apertureString += "> ";
  }
  apertureString += "Aperture: f/";
  apertureString += String(apertures[apertureToDisplay]);
  display.drawString(0, 52, apertureString);

  if (priorityMode == ExposurePriority)
  {
    display.setColor(INVERSE);
    display.fillRect(0, 52, 128, 13);
  }

  // flip

  display.display();
}

bool readButtons()
{
  // look for rising edge - button release
  int nextPinMeterMode = digitalRead(PIN_METER_MODE);
  int nextPinLeft = digitalRead(PIN_LEFT);
  int nextPinRight = digitalRead(PIN_RIGHT);
  bool buttonPressed = false;

  if (pinMeterMode == LOW && nextPinMeterMode == HIGH)
  {
    setDisplayState();
    buttonPressed = true;
  }
  else if (pinLeft == LOW && nextPinLeft == HIGH)
  {
    setPinLeft();
    buttonPressed = true;
  }
  else if (pinRight == LOW && nextPinRight == HIGH)
  {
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
  setupSPIFFS();
  isoIndex = readISO();
  drawDisplayState();
}

void loop()
{
  bool buttonPressed = readButtons();
  bool displayNeedsUpdate = false;
  if (buttonPressed)
  {
    idleTimer = millis();
    displayNeedsUpdate = true;
  }
  long timeSinceIdle = millis() - dataTimer;
  if (timeSinceIdle > DATA_IDLE)
  {
    dataTimer = millis();
    updateEV();
    displayNeedsUpdate = true;
  }
  if (displayNeedsUpdate)
  {
    drawDisplayState();
  }
}