
## Documentation


### Hardware 


Flight Inputs 

- Radiolink REF v1.1 + T8FB (programmable rc controller with 8 channels)



Data interface  
- Generic TSX108 5v - 3.3v logic level shifter (lets RX speak to Esp32)
- 0.1 uF Barrel Capacitor (signal smoothing)


The Brains
This system is built on the single core Esp32 C3 variant, with 160Mhz of processing speed and 4MB of memory. 

- 160 MHZ CPU speed
- 4MB memory
- Onboard NeoPixel
- 30 reprogrammable pins
- 5v input pins
- 3v output pins 



Supporting Sensors

- Generic MPU6050 6 axis accelerometer (aircraft behavior sensing)
- Generic BMP 280 pressure sensor (aircraft altitude sensing)
- Ublox GY521 GPS sensor (aircraft location sensing)  


#### Please keep in mind when implementing a similar setup will be required. 


### Wiring setup 

Let me preface this section by noting that I am not particularly experienced with soldering/making electronic connections. If you see something that can be improved please do that, and if my work was enough to bother you then punch the air a few times. 


I wanted all the data lines, power rails, sensors to sit on one side, and all of the electronics that are then controlled to be plugged in to the other side. In my opinion it was more logical to have inputs on side, and outputs on the other. If you disagree feel free to punch the air once more. 


### V 1.0 Wiring

Here is a diagram on how each electronic part is interacting with each other. I'll explain in sections their functions, issues and notes. 


#### Power Supply 

To make this system a portable and more of a drop in system, it will be powered by the basic electronics of the drone. Since the Esp32 C3 variant can accept 5v, it can draw power from the radiolink RX itself, since it works in 5v. You could actually use something like a dupont connection and power it directly from the ESC which is also perfectly functional. 



In my case 5v input/GND are next to pin 10. This will be important later. 


This flight controller has to change the behavior of the aircraft for desired performance and control. Common 9 gram servos support 3.3v and 5v, with the latter resulting in faster reponses and movements. This was an early optimization. Also, powering multipe servos through with the 3v on board resulted in the board resetting/instability.


Solder heard rails for 5v/GND in on the matching location on the board. 

[image]

Solder a 3pin header rail/ connector to pins 4,5,6,7. These will be signal out pins to the servos, then solder a jumper wire from the 5v and GND to supply the servos. 

[image]

Now on to supplying power to the sensors. 

Majority of Esp32 compatible sensors accept 3.3v logic which is convinient for powering right off the board.

[image]

Solder header rails for GND and 3V. This will give you some ease in powering the sensors in a flexible way.


#### RX Data Interface

I initially considered making voltage dividers using two resistors, which is one way of communicating between logic levels. But this has drawbacks, such has giving off heat and also requiring an individual voltage divider for each channel. You can imagine how tedious it can become. Plus finding the right resistor combo in stores was not something I wanted to do. 


The TSX108E is a 3.3v - 5 logic level shifter. The reason I chose this primarily is because it supports 8 channels of level shifting. This seemed like a great win, 8 data lines for 8 channels of control, another early optimization. Until ofcourse I found in testing that the shifter is not the best with PWM signals. 

I had only wired 1 channel when I realized that my Radiolink RX supported PWM, PPM and SBUS. PPM and SBUS are digital signals that can serve all channels on a single line, which is great for saving time and Hardware. Optimization #3.

[image]


So on the logic level shifter, the left side was 3.3v in, and right side was 5v in.
The yellow cable supplies 3v from the board to it on pin VA, white supplying signal wired to pin 10 on the board to A1. The purple connects from GND from the board to the GND on the shifter. 

VB connects to the 5v on the RX (red wire), B1 connects to signal on the RX (white wire, right hand side), and GND on the RX connects to the GND on the shifter (black wire).


[image]


Now on the reverse side, connect VA to OE. For signal smoothing connect a 0.1uF barrel capacitor (long leg goes to VA, short goes to GND, DO NOT MIX UP)


If you are using the same RX, the R8EF, connect the rx data interface to channel 2 on the RX.


#### Sensor Data Interface


The same pins can be used for many sensors, which is great. 

On Pins GND, 3, 2 solder rails provide an interface to the different sensors. The same pins support all of the sensors in this project. 