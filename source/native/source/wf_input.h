#ifndef WF_INPUT_H
#define WF_INPUT_H
#include <stdbool.h>
#include <stdint.h>

/* Logical inputs only. Physical 3DS button mapping is a separate adapter. */
typedef struct {
    uint32_t held,pressed,released;
    unsigned direction;
    bool attached;
} WfInput;
bool wf_input_update(WfInput *input,uint32_t buttons,unsigned direction,bool attached);
bool wf_input_pressed(const WfInput *input,unsigned player,unsigned button);
bool wf_input_released(const WfInput *input,unsigned player,unsigned button);
bool wf_input_direction(const WfInput *input,unsigned player,unsigned direction);
void wf_input_clear_edges(WfInput *input);
/* Poll/render frequency may differ from 50Hz simulation: latch edges until
 * consumed by a game tick. Axes are -1..1, positive y means up. */
bool wf_input_latch_axes(WfInput *input,uint32_t buttons,int x,int y);
/* Cardinal adapter for Circle Pad. Positive y is up. D-pad takes priority.
 * Engage32/release22 dead zone; 25% axis-switch hysteresis, no diagonals. */
typedef struct {int x,y;} WfCardinal;
bool wf_input_cardinal(WfCardinal*,int pad_x,int pad_y,int digital_x,int digital_y);
#endif
