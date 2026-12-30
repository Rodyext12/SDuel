#ifndef  BB_KEYBINDS_HPP
# define BB_KEYBINDS_HPP

// - Antoine

//# error "no code was tested yet, do not use"


/*
*  this file is used to have a layer in between the player interaction and raylib api.
*    the input manager is try to pull all the event at once.
*       - keybord
*       - mouse
*       - gamepad
*    the idea is to be able to customise those input at run time,
*    and have a switch menu to rebind them yourself.
*    -
?   note:
*       it late and i’m not sure witch one of you are working on the save system,
*       but feel free to implement a `ExportKeybind()` or something similar to get them in and out at startup.
*/


// all the current action the player can do as inputs
typedef enum {
    BB_MOVE_FORWARD,
    BB_MOVE_BACKWARD,
    BB_MOVE_LEFT,
    BB_MOVE_RIGHT,
    //-         //
    BB_MOVE_JUMP,
    BB_MOVE_CROUCH,
    //-         //
    BB_SWITCH_PREV_WEPON,
    //-         //
    BB_SWITCH_WEPON_1,
    BB_SWITCH_WEPON_2,
    BB_SWITCH_WEPON_3,
    BB_SWITCH_WEPON_4,
    BB_SWITCH_WEPON_5,
    BB_SWITCH_WEPON_6,
    BB_SWITCH_WEPON_7,
    BB_SWITCH_WEPON_8,
    BB_SWITCH_WEPON_9,
    BB_SWITCH_WEPON_10,
    //-         //
    BB_INSPECT_WEPON,
    BB_RELOAD_WEPON,
    //-         //
    BB_AIM_WEPON,
    BB_SHOOT_WEPON,
    //-         //
    BB_KEYBINDS_SIZE // keep in last to know the size of enum
}  bb_keybind;


// can use with bitwise operator to allow multie input metod
typedef enum {
    bb_input_none = 0b0,
    bb_mouse      = 0b001,
    bb_keybord    = 0b010,
    bb_gamepad    = 0b100,
}  bb_input_type;

typedef struct {
    bb_input_type  input;
    int            key;
    int            gamePadKey;
    float          value;
    // use a float for gamepad,
    // and keybord that can preduce none binary inputs
}  input_value;

#include <map>

typedef  int  bb_key;

typedef  std::map<bb_key, input_value>  bb_inputs;
typedef  bb_inputs::iterator          bb_input_it;
typedef  bb_inputs::const_iterator  c_bb_input_it;

class bb_inputs_manager {
    public:
        bb_inputs_manager();
        ~bb_inputs_manager();
        //-            //
        void           Rebind(bb_keybind action, int key, bb_input_type type = bb_keybord);
        void           RebindAll(bb_keybind action[BB_KEYBINDS_SIZE], int key[BB_KEYBINDS_SIZE], bb_input_type type = bb_keybord);
        //-            //
        void           UpdateInput(void);
        //-            //
        bb_input_type  GetInputMode(void) const;
        void           SetCurrentInput(bb_input_type type);
        //-            //
        bool           IsActionSet(bb_keybind action) const;
        //-            //
        float          ReadAction(bb_keybind action) const;
    private:
        bb_inputs      __inputs;
        short          __current = bb_keybord | bb_mouse; // default keybord and mouse
};


#endif