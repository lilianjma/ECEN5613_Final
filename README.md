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
