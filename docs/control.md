# Control

## UART State machine

The UART state machine has an associated stack, to hold specific values that would otherwise have to be represented by a proliferation of states.

In the diagram, `BACK` is Ctrl+D.

```plantuml
skinparam stateDiagramEdgeLabelStyle node
[*] --> Ready : / setup stack

Ready --> [*] : R / REBOOT
note on link : total reset

Ready --> Ready : D / dump()
note on link : Dump memory to UART

Ready --> Awaiting_Joint : C
note on link : Calibration mode
Awaiting_Joint -> Ready : BACK
Awaiting_Joint -> Awaiting_Joint : P / program()

Awaiting_Joint -> Awaiting_Leg : JOINT / push(JOINT)
note on link : JOINT is <A/H/K>

Awaiting_Leg -> Awaiting_Joint : BACK / pop()
Awaiting_Leg -> Awaiting_Leg : P / program()


Awaiting_Leg --> Awaiting_Position : LEG / push(LEG)
note on link : LEG is 0-5

Awaiting_Position -> Awaiting_Leg : BACK / pop()
Awaiting_Position -> Awaiting_Position : P / program()

Awaiting_Position -> Modify : POSITION / push(POSITION), move_to(POSITION)
note on link
  + is the +90° position
  C is the 0° position
  - is the -90° position
end note

Modify -> Modify : w / adjust(+1)
Modify -> Modify : s / adjust(-1)
Modify -> Modify : W / adjust(+10)
Modify -> Modify : S / adjust(-10)
Modify -> Modify : P / program()

Modify --> Awaiting_Position : BACK / pop()
```

`adjust(n)` changes the picked position of the picked joint by n µs and moves the joint there. It keeps the ends within the servo's range (500 to 2500 µs) and on their side of the centre, and the centre between the ends.

`program()` writes every joint's calibration to the EEPROM (see `src/servo_config.h` for the layout), where it is loaded from at startup.
