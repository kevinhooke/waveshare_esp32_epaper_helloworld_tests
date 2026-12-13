arduino-cli compile --upload -p /dev/cu.usbmodem101 \
  --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,PSRAM=opi,FlashSize=8M \
  --libraries ../libraries .
