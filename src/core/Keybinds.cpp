# include "Keybinds.hpp"
# include "types.hpp"


const int bb_default_keys[BB_KEYBINDS_SIZE][2] = {
    { bb_keybord, KEY_W },            // BB_MOVE_FORWARD
    { bb_keybord, KEY_S },            // BB_MOVE_BACKWARD
    { bb_keybord, KEY_A },            // BB_MOVE_LEFT
    { bb_keybord, KEY_S },            // BB_MOVE_RIGHT
    //-                               //
    { bb_keybord, KEY_SPACE },        //BB_MOVE_JUMP
    { bb_keybord, KEY_C },            //BB_MOVE_CROUCH
    //-                               //
    { bb_keybord, KEY_Q },            //BB_SWITCH_PREV_WEPON
    //-                               //
    { bb_keybord, KEY_ONE },          //BB_SWITCH_WEPON_1
    { bb_keybord, KEY_TWO },          //BB_SWITCH_WEPON_2
    { bb_input_none, KEY_NULL },      //BB_SWITCH_WEPON_3  - unuse for now
    { bb_input_none, KEY_NULL },      //BB_SWITCH_WEPON_4  - unuse for now
    { bb_input_none, KEY_NULL },      //BB_SWITCH_WEPON_5  - unuse for now
    { bb_input_none, KEY_NULL },      //BB_SWITCH_WEPON_6  - unuse for now
    { bb_input_none, KEY_NULL },      //BB_SWITCH_WEPON_7  - unuse for now
    { bb_input_none, KEY_NULL },      //BB_SWITCH_WEPON_8  - unuse for now
    { bb_input_none, KEY_NULL },      //BB_SWITCH_WEPON_9  - unuse for now
    { bb_input_none, KEY_NULL },      //BB_SWITCH_WEPON_10 - unuse for now
    //-                               //
    { bb_keybord, KEY_F },            //BB_INSPECT_WEPON
    { bb_keybord, KEY_R },            //BB_RELOAD_WEPON
    //-                               //
    { bb_mouse, MOUSE_BUTTON_LEFT },  //BB_AIM_WEPON
    { bb_mouse, MOUSE_BUTTON_RIGHT }, //BB_SHOOT_WEPON
};

bb_inputs_manager::bb_inputs_manager(void)  {
    for (int i = 0; i < BB_KEYBINDS_SIZE; i++) {
    const input_value v = {
        .input = (bb_input_type)bb_default_keys[i][0],
        .key = bb_default_keys[i][1],
        .gamePadKey = 0,
        .value = 0.f,
    };
    __inputs[(bb_key)(BB_MOVE_FORWARD + i)] = v;
    }
}

bb_inputs_manager::~bb_inputs_manager(void) {  }

// rebind a action to a key from mouse or keybord or gamepad
void  bb_inputs_manager::Rebind(bb_keybind action, int key, bb_input_type type) {
    const input_value v = {
        .input = type,
        .key = (type == (bb_keybord || bb_mouse) ? key : 0),
        .gamePadKey = (type == bb_gamepad ? key : 0),
        .value = 0,
    };
    __inputs[action] = v;
}


void  bb_inputs_manager::RebindAll(bb_keybind action[BB_KEYBINDS_SIZE], int key[BB_KEYBINDS_SIZE], bb_input_type type) {
    for (int i = 0; i < BB_KEYBINDS_SIZE; i++) {
        Rebind(action[i], key[i], type);
    }
}


// update all the input for all the action
void  bb_inputs_manager::UpdateInput(void) {
    bb_input_it it = __inputs.begin();
    for (; it != __inputs.end(); it++) {
        input_value& v = it->second;
        //  use else if so keybord and gamepad are use: keybord always win over gamepad
        //* - keybord > mouse > gamepad
        if (v.input == bb_input_none) { continue; }
        else if (v.input & bb_keybord) { v.value = IsKeyDown(v.key); }
        else if (v.input & bb_mouse)   { v.value = IsMouseButtonDown(v.key); }
        else if (v.input & bb_gamepad) { v.value = IsGamepadButtonDown(0, v.gamePadKey); }
    }
}

// return keybord or any other inputs
bb_input_type  bb_inputs_manager::GetInputMode(void) const { 
    return (bb_input_type)__current;
}


void  bb_inputs_manager::SetCurrentInput(bb_input_type type) {
    __current = type;
}


// look to see if an action is associated to a raylib input
bool  bb_inputs_manager::IsActionSet(bb_keybind action) const {
    c_bb_input_it it = __inputs.find(action);
    if (it == __inputs.end()) {
        return false;
    }
    return (it->second.key != 0 || it->second.gamePadKey != 0);
}


// return the status of a action
float  bb_inputs_manager::ReadAction(bb_keybind action) const {
    c_bb_input_it it = __inputs.find(action);
    if (it == __inputs.end()) {
        return 0;
    }
    return it->second.value;
}