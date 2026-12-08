# ECEN5613_Lab4

## References 
LCD Controller: [HD44780U LCD-II datasheet](./resources/HD44780U_LCD-II_Datasheet.pdf)

Split flap open source module: [HD44780U LCD-II datasheet](https://makerworld.com/en/models/1309545-split-flap-display-flap-customiser#profileId-1343574)

## Useful Commands 
Find COM Port:  
`Get-PnpDevice -PresentOnly -Class Ports | Select-Object Status, FriendlyName, InstanceId`
