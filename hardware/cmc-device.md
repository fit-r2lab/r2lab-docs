---
title: CMC device
---

# CMC device

The nodes are remotely controlled through a Chassis Manager (CM) card, designed
by NITlab; here are their documents about it.

| document | about |
|---|---|
| {download}`Configuring the CM card <configuring-cm-card.pdf>` | uploading the firmware with the Arduino IDE, including the MAC and IP addresses |
| {download}`Installing the USRP CM card <installation-of-nitos-usrp-cm.pdf>` | the extra card that switches an USRP device on and off, and how to connect it |
| {download}`Installing the USRP CM card, v2 <installation-of-nitos-usrp-cm-v2.pdf>` | the same for version 2 of that card, with its additional USB 3.0 controller |

## Notes on cabling

These notes are about the installation of the USRP extension of the CM card; see
the NITlab documents above for general information.

### Orientation of the Dupont connector

As explained in the NITOS guide, the 4-wire Dupont cable connects the 2 CM cards :

 * main CM card is the one inside the node metal box
 * extension card is the one inside the little plastic box
 
In addition the 2 Ground pins  - labelled `GND` - must be connected together, as follows :

![ground to ground connection](cmc-device/ground-to-ground.png)

However the dupont cables can be used in both directions on any of their ends, so here is our convention to avoid mis-connections :

 * on each end there is a black plastic block connector
 * one side of the connector is plain, the other one has 4 holes (see figures)

****
**Plain side of the connector**

![plain side of the connector](cmc-device/connector-plain.png)
****
**Holed side of the connector**

![holed side of the connector](cmc-device/connector-holed.png)
****
 
 * inside the box, the **holed side** of the connector is oriented **towards the inside of the box**
 * on the USRP CMC, the **holed side** of the connector is **upwards**

![connector inside](cmc-device/connector-inside.png)

![connector usrp](cmc-device/connector-usrp.png)


### USB cables

It is important to use a **small cable between the CM extension card and the USRP device**.


We have figured that the length of the USB cables could hinder the overall connection speed between CPU and USRP.

Here's a summary of the observations made at the time; blue means a small 30cm-ish USB3 cable, black means a more regular length cable

```
Node -> blue  -> CMC -> blue  -> USRP (total : 60cm)  : OK (16s)
Node -> black -> CMC -> blue  -> USRP (total : 1.30m) : OK (16s)
Node -> blue  -> CMC -> black -> USRP (total : 1.30m) : KO (64s)
Node -> black -> CMC -> black -> USRP (total : 2m)    : KO (64s)
```
