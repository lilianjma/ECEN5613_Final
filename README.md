# ECEN5613_Lab4

## References 
I2C Protocol: [https://github.com/elissabk/I2C-EEPROM/blob/main/24LC16B.c](https://github.com/elissabk/I2C-EEPROM/blob/main/24LC16B.c) 
LCD Controller: [HD44780U LCD-II datasheet](./resources/HD44780U_LCD-II_Datasheet.pdf) 
Split flap open source module: [HD44780U LCD-II datasheet](https://makerworld.com/en/models/1309545-split-flap-display-flap-customiser#profileId-1343574)

## Useful Commands 
COM Port:  
`Get-PnpDevice -PresentOnly -Class Ports | Select-Object Status, FriendlyName, InstanceId`

0 0 0 0 0   0 0 0 0 0
0 0 0 0 0   0 0 0 0 0
0 0 1 0 1   0 0 0 0 1
0 1 1 1 1   0 0 0 1 0
1 1 1 1 1   1 1 1 0 0
0 0 1 1 1   1 1 1 0 0
0 0 1 0 1   0 0 1 0 0

# Lilian todo
somethings that might cause error: 
1. the number of steps gets offset because there are 4096 motor steps per revolution and one character averages 85 1/3 steps, thus if only moving forward once every character, itll be offset.

    mickey mouse solution: home it before every character call. 
    less micky mouse solution: 