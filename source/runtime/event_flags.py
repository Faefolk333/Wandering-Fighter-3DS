"""Frame event flags from Nebula Event.cs and Anaconda GROUP_FLAGS.

Both place Inactive at bit 14. Bit 7 is Break/ComplexGroup, NOT disabled.
This does not implement every Break/ComplexGroup scheduling behaviour.
"""
EVENT_INACTIVE=1<<14
def event_inactive(event):
    return bool(event['flags']&EVENT_INACTIVE)
