# include "Keybinds.hpp"
# include "types.hpp"



const int bb_default_keys[BB_KEYBINDS_SIZE][4] = {
    { bb_game_input, bb_keybord,    KEY_W, false },             // BB_MOVE_FORWARD
    { bb_game_input, bb_keybord,    KEY_S, false },             // BB_MOVE_BACKWARD
    { bb_game_input, bb_keybord,    KEY_A, false },             // BB_MOVE_LEFT
    { bb_game_input, bb_keybord,    KEY_D, false },             // BB_MOVE_RIGHT
    //-            |                |                           //
    { bb_game_input, bb_keybord,    KEY_SPACE, false },         //BB_MOVE_JUMP
    { bb_game_input, bb_keybord,    KEY_C, false },             //BB_MOVE_CROUCH
    //-            |                |                           //
    { bb_game_input, bb_keybord,    KEY_Q , true },             //BB_SWITCH_PREV_WEPON
    //-            |                |                           //
    { bb_game_input, bb_keybord,    KEY_ONE , true },           //BB_SWITCH_WEPON_1
    { bb_game_input, bb_keybord,    KEY_TWO , true },           //BB_SWITCH_WEPON_2
    { bb_game_input, bb_input_none, KEY_NULL, false },          //BB_SWITCH_WEPON_3  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL, false },          //BB_SWITCH_WEPON_4  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL, false },          //BB_SWITCH_WEPON_5  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL, false },          //BB_SWITCH_WEPON_6  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL, false },          //BB_SWITCH_WEPON_7  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL, false },          //BB_SWITCH_WEPON_8  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL, false },          //BB_SWITCH_WEPON_9  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL, false },          //BB_SWITCH_WEPON_10 - unuse for now
    //-            |                                            //
    { bb_game_input, bb_keybord,    KEY_F, true },              //BB_INSPECT_WEPON
    { bb_game_input, bb_keybord,    KEY_R, true },              //BB_RELOAD_WEPON
    //-            |                |                           //
    { bb_game_input, bb_mouse,      MOUSE_BUTTON_RIGHT, false },//BB_AIM_WEPON
    { bb_game_input, bb_mouse,      MOUSE_BUTTON_LEFT,  false },//BB_SHOOT_WEPON
    //-  MENU      |                |                           //
    { bb_menu_input, bb_keybord,    KEY_UP     , true},         //BB_MENU_UP
    { bb_menu_input, bb_keybord,    KEY_DOWN   , true},         //BB_MENU_DOWN
    { bb_menu_input, bb_keybord,    KEY_LEFT   , true},         //BB_MENU_LEFT
    { bb_menu_input, bb_keybord,    KEY_RIGHT  , true},         //BB_MENU_RIGHT
    { bb_menu_input, bb_keybord,    KEY_SPACE  , true},         //BB_MENU_CONFIM
    { bb_menu_input, bb_keybord,    KEY_ESCAPE , true},         //BB_MENU_BACK
};

bb_inputs_manager::bb_inputs_manager(void)  {
    for (int i = 0; i < BB_KEYBINDS_SIZE; i++) {
        input_value v;
        v.input.set(bb_default_keys[i][0]);
        v.input.set(bb_default_keys[i][1]);
        v.key = bb_default_keys[i][2]; // default init don't care about gamepad
        v.input.set(bb_input_press, bb_default_keys[i][3]);
        v.gamePadKey = 0;
        v.value = 0;
        keyBinds[(bb_keybind)(BB_MOVE_FORWARD + i)] = v;
    }
    flags.set(bb_keybord);
    flags.set(bb_mouse);
    flags.set(bb_game_input);
    //int i = 0;
    //bb_input_it it = __keyBinds.begin();
    //for ( ; it != __keyBinds.end(); it++) {
    //    printf("[%d] %c\n", i, it->second.key);
    //    i++;
    //}
}

bb_inputs_manager::~bb_inputs_manager(void) {  }

// rebind a action to a key from mouse or keybord or gamepad
void  bb_inputs_manager::Rebind(bb_keybind action, bb_input_read_mode readMode, bb_physical_device device, int key, bool pressMode = false) {
    input_value v;
    v.input.set(readMode);
    v.input.set(device);
    v.input.set(bb_input_press, pressMode);
    if ((bb_input_type)device == bb_gamepad) { v.gamePadKey = key; }
    else  { v.key = key; }
    keyBinds[action] = v;
}


void  bb_inputs_manager::RebindNAction(size_t size, bb_keybind* action, bb_input_read_mode* readMode, bb_physical_device* device, int* key, bool* pressMode) {
    for (size_t i = 0; i < size; i++) {
        Rebind(action[i], readMode[i], device[i], key[i], pressMode[i]);
    }
}


// update all the input for all the action
void  bb_inputs_manager::UpdateInput(void) {
    if (!flags.test(bb_readMode_game) && !flags.test(bb_readMode_menu)) { return ; }
    const bool gameMode = flags.test(bb_game_input);
    bb_input_it it = keyBinds.begin();
    for (; it != keyBinds.end(); it++) {
        input_value& v = it->second;
        //  use else if so keybord and gamepad are use: keybord always win over gamepad
        //* - keybord > mouse > gamepad
        v.value = 0;
        if (v.input == bb_input_none) { continue; }
        // grab only value if the mode is the same as the input
        if (gameMode == (v.input.test(bb_game_input))) {
            if (!v.input.test(bb_input_press)) {
                if      (v.input.test(bb_keybord)) { v.value = IsKeyDown(v.key); }
                else if (v.input.test(bb_mouse))   { v.value = IsMouseButtonDown(v.key); }
                else if (v.input.test(bb_gamepad)) { v.value = IsGamepadButtonDown(0, v.gamePadKey); }
            } else {
                if      (v.input.test(bb_keybord)) { v.value = IsKeyPressed(v.key); }
                else if (v.input.test(bb_mouse))   { v.value = IsMouseButtonPressed(v.key); }
                else if (v.input.test(bb_gamepad)) { v.value = IsGamepadButtonPressed(0, v.gamePadKey); }
            }
        }
    }
}


// look to see if an action is associated to a raylib input
bool  bb_inputs_manager::IsActionSet(bb_keybind action) const {
    c_bb_input_it it = keyBinds.find(action);
    if (it == keyBinds.end()) {
        return false;
    }
    return (it->second.key != 0 || it->second.gamePadKey != 0);
}


// return the status of a action
float  bb_inputs_manager::ReadAction(bb_keybind action) const {
    c_bb_input_it it = keyBinds.find(action);
    if (it == keyBinds.end()) {
        return 0;
    }
    return Clamp(it->second.value, -1.f, 1.f);
}

void bb_inputs_manager::UpdateReadMode(bb_input_read_mode mode) {
    flags.set(bb_readMode_game, false);
    flags.set(bb_readMode_menu, false);
    // if bb_readMode_node, all input ignore
    if (mode != bb_readMode_node) {
        flags.set(mode);
    }
}