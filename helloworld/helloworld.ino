void setup() {
  // The code here runs once:
  Serial.begin(9600);  // Initialize serial communication and set the baud rate to 9600
  while (!Serial){
    ; // Wait for serial port connection to be established
  }
  Serial.println("Hello World!");  // Send the string "Hello World!" through the serial port and wrap the line
}

void loop() {
  // The code here repeats over and over again:
}
