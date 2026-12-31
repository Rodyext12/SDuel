# include "Keybinds.hpp"
# include "types.hpp"
# include <bitset>


const int bb_default_keys[BB_KEYBINDS_SIZE][3] = {
    { bb_game_input, bb_keybord,    KEY_W },             // BB_MOVE_FORWARD
    { bb_game_input, bb_keybord,    KEY_S },             // BB_MOVE_BACKWARD
    { bb_game_input, bb_keybord,    KEY_A },             // BB_MOVE_LEFT
    { bb_game_input, bb_keybord,    KEY_D },             // BB_MOVE_RIGHT
    //-            |                |                    //
    { bb_game_input, bb_keybord,    KEY_SPACE },         //BB_MOVE_JUMP
    { bb_game_input, bb_keybord,    KEY_C },             //BB_MOVE_CROUCH
    //-            |                |                    //
    { bb_game_input, bb_keybord,    KEY_Q },             //BB_SWITCH_PREV_WEPON
    //-            |                |                    //
    { bb_game_input, bb_keybord,    KEY_ONE },           //BB_SWITCH_WEPON_1
    { bb_game_input, bb_keybord,    KEY_TWO },           //BB_SWITCH_WEPON_2
    { bb_game_input, bb_input_none, KEY_NULL },          //BB_SWITCH_WEPON_3  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL },          //BB_SWITCH_WEPON_4  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL },          //BB_SWITCH_WEPON_5  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL },          //BB_SWITCH_WEPON_6  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL },          //BB_SWITCH_WEPON_7  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL },          //BB_SWITCH_WEPON_8  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL },          //BB_SWITCH_WEPON_9  - unuse for now
    { bb_game_input, bb_input_none, KEY_NULL },          //BB_SWITCH_WEPON_10 - unuse for now
    //-            |                                     //
    { bb_game_input, bb_keybord,    KEY_F },             //BB_INSPECT_WEPON
    { bb_game_input, bb_keybord,    KEY_R },             //BB_RELOAD_WEPON
    //-            |                |                    //
    { bb_game_input, bb_mouse,      MOUSE_BUTTON_RIGHT },//BB_AIM_WEPON
    { bb_game_input, bb_mouse,      MOUSE_BUTTON_LEFT }, //BB_SHOOT_WEPON
    //-  MENU      |                |                    //
    { bb_menu_input, bb_keybord,    KEY_UP },            //BB_MENU_UP
    { bb_menu_input, bb_keybord,    KEY_DOWN },          //BB_MENU_DOWN
    { bb_menu_input, bb_keybord,    KEY_LEFT },          //BB_MENU_LEFT
    { bb_menu_input, bb_keybord,    KEY_RIGHT },         //BB_MENU_RIGHT
    { bb_menu_input, bb_keybord,    KEY_SPACE },         //BB_MENU_CONFIM
    { bb_menu_input, bb_keybord,    KEY_ESCAPE },        //BB_MENU_BACK
};

bb_inputs_manager::bb_inputs_manager(void)  {
    for (int i = 0; i < BB_KEYBINDS_SIZE; i++) {
        input_value v;
        v.input.set(bb_default_keys[i][0]);
        v.input.set(bb_default_keys[i][1]);
        v.key = bb_default_keys[i][2];
        v.gamePadKey = 0;
        v.value = 0;
        __keyBinds[(bb_keybind)(BB_MOVE_FORWARD + i)] = v;
    }
    __flags.set(bb_keybord);
    __flags.set(bb_mouse);
    __flags.set(bb_game_input);
    int i = 0;
    bb_input_it it = __keyBinds.begin();
    for ( ; it != __keyBinds.end(); it++) {
        printf("[%d] %c\n", i, it->second.key);
        i++;
    }
    printf("move foward: %c\n", __keyBinds[BB_MOVE_FORWARD].key);
    printf("move backward: %c\n", __keyBinds[BB_MOVE_BACKWARD].key);
}

bb_inputs_manager::~bb_inputs_manager(void) {  }

// rebind a action to a key from mouse or keybord or gamepad
void  bb_inputs_manager::Rebind(bb_keybind action, int key, bb_input_type type) {
    const bool noneGamePad = (bb_keybord & type || bb_mouse & type);
    const input_value v = {
        .input = type,
        .key = (type == noneGamePad ? key : 0),
        .gamePadKey = (type == !noneGamePad ? key : 0),
        .value = 0,
    };
    __keyBinds[action] = v;
}


void  bb_inputs_manager::RebindAll(bb_keybind action[BB_KEYBINDS_SIZE], int key[BB_KEYBINDS_SIZE], bb_input_type type[BB_KEYBINDS_SIZE]) {
    for (int i = 0; i < BB_KEYBINDS_SIZE; i++) {
        Rebind(action[i], key[i], type[i]);
    }
}


// update all the input for all the action
void  bb_inputs_manager::UpdateInput(void) {
    const bool gameMode = __flags.test(bb_game_input);
    bb_input_it it = __keyBinds.begin();
    for (; it != __keyBinds.end(); it++) {
        input_value& v = it->second;
        //  use else if so keybord and gamepad are use: keybord always win over gamepad
        //* - keybord > mouse > gamepad
        v.value = 0;
        if (v.input == bb_input_none) { continue; }
        // grab only value if the mode is the same as the input
        else if (gameMode == (v.input.test(bb_game_input))) {
            if      (v.input.test(bb_keybord)) { v.value = IsKeyDown(v.key); }
            else if (v.input.test(bb_mouse))   { v.value = IsMouseButtonDown(v.key); }
            else if (v.input.test(bb_gamepad)) { v.value = IsGamepadButtonDown(0, v.gamePadKey); }
        }
    }
}


// look to see if an action is associated to a raylib input
bool  bb_inputs_manager::IsActionSet(bb_keybind action) const {
    c_bb_input_it it = __keyBinds.find(action);
    if (it == __keyBinds.end()) {
        return false;
    }
    return (it->second.key != 0 || it->second.gamePadKey != 0);
}


// return the status of a action
float  bb_inputs_manager::ReadAction(bb_keybind action) const {
    c_bb_input_it it = __keyBinds.find(action);
    if (it == __keyBinds.end()) {
        return 0;
    }
    return Clamp(it->second.value, -1.f, 1.f);
}