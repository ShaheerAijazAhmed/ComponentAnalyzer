SMART COMPONENT ANALYZER - Arduino Nano (ATmega328P)
Finds: resistor, capacitor, diode, LED, NPN and PNP transistor (pins + hFE).

HOW TO UPLOAD
1. Unzip. Keep the folder "ComponentAnalyzer" with all 10 files inside it.
2. Arduino IDE: File > Open > ComponentAnalyzer.ino   (you should see 10 tabs)
3. Tools > Manage Libraries > install "LiquidCrystal I2C" (by Frank de Brabander)
4. Tools > Board: Arduino Nano.  Processor: ATmega328P (Old Bootloader).  Pick the COM port.
5. Disconnect any 10V supply (use USB only), then press Upload.

WIRING (must match Config.h)
  T1 -> A0 (direct wire)   680 ohm -> D8    470k -> D9
  T2 -> A1 (direct wire)   680 ohm -> D10   470k -> D11
  T3 -> A2 (direct wire)   680 ohm -> D12   470k -> D13
  Button: D2 to GND        LCD (I2C): SDA = A4, SCL = A5, 5V, GND
  Each 680 and 470k resistor goes from its Arduino pin to its terminal column.
  Never connect GND, 5V or VIN to T1-T3.
  If a pin differs, edit only Config.h.

FIRST RUN (self-test)
  Remove all parts from T1-T3. Hold the button, press reset, keep holding until
  the LCD says SELF TEST. It checks the wiring and saves the calibration.

USE
  Put a part on T1-T3, press the button, read the LCD. Press again for the next part.
  Discharge capacitors first. Never test powered circuits.
  Electrolytic capacitors: + on the lower-numbered terminal (T1 before T2 before T3).

TROUBLESHOOTING
  "Config.h: No such file" -> only the .ino was copied. Keep all 10 files together.
  No LCD text -> turn the blue contrast screw on the LCD backpack.
  Wrong values -> open Serial Monitor at 9600 and send the text to the developer.
