# Control

## UART State machine

The UART state machine has an associated stack, to hold specific values that would otherwise have to be represented by a proliferation of states.

```plantuml
skinparam stateDiagramEdgeLabelStyle node
[*] --> Ready : / setup stack

Ready --> [*] : R / REBOOT
note on link : total reset

Ready --> Ready : D / dump()
note on link : Dump memory to UART

Ready --> Awaiting_Joint : C
note on link : Calibration mode
Awaiting_Joint -> Ready : ESC

Awaiting_Joint -> Awaiting_Leg : JOINT / push(JOINT)
note on link : JOINT is <A/H/K>

Awaiting_Leg -> Awaiting_Joint : ESC / pop()


Awaiting_Leg --> Awaiting_Position : LEG / push(LEG)
note on link : LEG is 0-5

Awaiting_Position -> Awaiting_Leg : ESC / pop()

Awaiting_Position -> Modify : POSTION / push(POSITION)
note on link
  P is the +90° position
  C is the 0° position
  M is the -90° position
end note

Modify -> Modify : w / increase_pos(POSITION, LEG, JOINT)
Modify -> Modify : s / decrease_pos(POSITION, LEG, JOINT)
Modify -> Modify : C / commit(POSITION, LEG, JOINT)

Modify --> Awaiting_Position : ESC / pop()
```
