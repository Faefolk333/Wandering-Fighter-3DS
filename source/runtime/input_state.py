"""Logical Joystick2 input: button numbers are 1-based, centered direction is 8."""
from dataclasses import dataclass,field

@dataclass
class InputState:
    buttons: set=field(default_factory=set)
    pressed: set=field(default_factory=set)
    released: set=field(default_factory=set)
    direction: int=8
    attached: bool=True

    def update(self,buttons=(),direction=8,attached=True):
        buttons=set(buttons) if attached else set()
        if any(not isinstance(b,int) or b<1 for b in buttons):raise ValueError('button numbers must be positive integers')
        if not 0<=direction<=8:raise ValueError('invalid Joystick2 direction')
        self.pressed=buttons-self.buttons;self.released=self.buttons-buttons
        self.buttons=buttons;self.direction=direction if attached else 8;self.attached=attached

    def clear_edges(self):self.pressed.clear();self.released.clear()
