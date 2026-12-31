#ifndef  BB_KEYBINDS_HPP
# define BB_KEYBINDS_HPP

# include <map>
# include <bitset>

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
    //- MENU    //
    BB_MENU_UP,     //|-----
    BB_MENU_DOWN,   //|
    BB_MENU_LEFT,   //| unsure if we are going to use this
    BB_MENU_RIGHT,  //|
    BB_MENU_CONFIM, //|
    BB_MENU_BACK,   //|----
    //-         //
    BB_KEYBINDS_SIZE // keep in last to know the size of enum
}  bb_keybind;

// were you store bb_keybind
typedef  int16_t  bb_key;


// can use with bitwise operator to allow multie input metod
typedef enum {
    bb_input_none  = 0,
    bb_mouse       = 1,
    bb_keybord     = 2,
    bb_gamepad     = 3,
    /*
    * bb_mouse_x_vel|
    * bb_mouse_y_vel|
    - - -           | we don’t use for mouse and joystick input,
    * bb_gamepad_l_x| for consistency we could add that to input manager so the are all,
    * bb_gamepad_l_y| game/ui input are computed at one point in code before the logic kick in.
    * *             |
    * bb_gamepad_r_x|
    * bb_gamepad_r_y|
    */
    //-              //
    bb_input_press = 4,
    //-              //
    bb_game_input  = 5, // game action
    bb_menu_input  = 6, // as movind in UI or pressing a button
    bb_off_inputs  = 7,
}  bb_input_type;


typedef enum {
    bb_device_none    = 0,
    bb_device_mouse   = bb_mouse,
    bb_device_keybord = bb_keybord,
    bb_device_gamepad = bb_gamepad,
}  bb_physical_device;


typedef enum {
    bb_readMode_node = 0,             // ignore all inputs
    bb_readMode_game = bb_game_input, // only read game input
    bb_readMode_menu = bb_menu_input, // only read menu input
}  bb_input_read_mode;



typedef struct {
    std::bitset<16> input;      // way you read the key / what it use for
    int             key;        // raylib key
    int             gamePadKey; // raylib gamepadkey
    float           value;      // return a value in bettween -1 and 1
    // use a float for gamepad,
    // and keybord that can preduce none binary inputs
}  input_value;

typedef  std::map<bb_key, input_value>  bb_inputs;
typedef  bb_inputs::iterator            bb_input_it;
typedef  bb_inputs::const_iterator    c_bb_input_it;

class bb_inputs_manager {
    public:
        bb_inputs_manager();
        ~bb_inputs_manager();
        //-              //
        void             Rebind(bb_keybind action, bb_input_read_mode readMode, bb_physical_device device, int key, bool pressMode = false);
        void             RebindNAction(size_t size, bb_keybind* action, bb_input_read_mode* readMode, bb_physical_device* device, int* key, bool* pressMode);
        //-              //
        void             UpdateReadMode(bb_input_read_mode mode);
        void             UpdateInput(void);
        //-              //
        bool             IsActionSet(bb_keybind action) const;
        //-              //
        float            ReadAction(bb_keybind action) const;
    private:
        bb_inputs        keyBinds;
        std::bitset<16>  flags;
};


#endif