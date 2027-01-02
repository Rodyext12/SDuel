#ifndef BB_AUDIO_MANAGER_HPP
#define BB_AUDIO_MANAGER_HPP


/*
*    this module is supposed to take care of all your audio need,
*    if you need another feature ask me or try to add it your self.
*    - - - 
*    
*/




#include "types.hpp"
#include <map>
#include <vector>
#include <array>

/*
    can we add that to `type.hpp`?
    usefull for platform assets
*/
# ifdef WIN32
#  define FILESEP '\\'
# else
#  define FILESEP '/'
# endif

// same for this macro (only use on static define array)
# define SizeOfArray(array) (sizeof(array) / sizeof(*array))

/*
*   define to 100, can’t imagine a world or a game where you want more than 100 noise/gunshot/footstep,
*   or other at the same time. Please don;t prove me otherwise.
*/
# define MAX_SOUND_PLAYING    100

typedef std::map<std::string, Sound>                 soundMap;
typedef std::map<std::string, Sound>::iterator       soundMap_it;
typedef std::map<std::string, Sound>::const_iterator soundMap_Cit;


// useful
typedef unsigned int sound_tag;
/*   - - - - - - - - - - - - - - - - - - - - - - - - - - - -
*    tag are used for targeting a smaller group of sound,
*    exp:
*        SetAudioVolume(“gun.mp3”, 0.5, 3);
*    and you have 2 `Sound_data`
*    with the same name gun.mp3
*    the value is 3 so only  the volume of sound gun.mp3 call with the tag 3 is modify
*    //
*    imagine this being useful to play audio from one player,
*    from somone else pov at different volume to represent distance
*    - - - - - - - - - - - - - - - - - - - - - - - - - - - -
*/


typedef struct {
    std::string_view  name;
    Sound             sound;
    sound_tag         tag;
    float             pan;   //0 to 1, 0.5
    float             pitch;
    float             volume;
} Sound_data;


typedef std::array<Sound_data, MAX_SOUND_PLAYING>    playingSound;

typedef unsigned int  nPlay;

typedef  struct {
    std::string musicPath;
    nPlay       n;
} MusicData;



typedef std::map<std::string, MusicData>                 musicMap;
typedef std::map<std::string, MusicData>::iterator       musicMap_it;
typedef std::map<std::string, MusicData>::const_iterator musicMap_Cit;

# define MAX_MUSIC_OPEN 3

typedef struct {
    float       time;
    float       total;
    Music       m;
    const char* name;
} pMusic;

typedef std::array<pMusic, MAX_MUSIC_OPEN>              MusicPLaying;

typedef enum  {
    e_sound = 1,
    e_music = 2,
}  audio_type;

class AudioManager {
    public:
        /**/
        AudioManager();
        ~AudioManager();
        bool    Init(void); //!
        void    Clean(void); //!
        void    Update(void); //!
        /**/
        size_t  ImportMusic(const char* const fullPathFolder); //!
        bool    StartMusic(void);  //todo: add shuffle
        bool    PlayMusicIndex(size_t i); //todo
        const   pMusic& GetCurrentMusic(void) const; //!
    private:
        // Setting
        bool  status         = false; // if init faild
        bool  shuffleMusique = false; //todo
        float fadeMusic      = 5.f;   //todo
    public:
        //--
        bool  AddAudio(const char*  path, audio_type type = e_sound);
        bool  AddAudio(const std::string& path, audio_type type = e_sound);
        //--
        bool  PlayAudio(const char*  name, float volume = 1.f, sound_tag tag = 0, audio_type type = e_sound);
        bool  PlayAudio(const std::string& name, float volume = 1.f, sound_tag tag = 0, audio_type type = e_sound);
        //
        //    Sound comming from you //todo
        void  SetAudioVolume(const std::string& name, float volume, sound_tag tag = 0, audio_type type = e_sound);
        //    Sound comming from somone else //todo
        void  SetAudioVolume3D(const std::string& name, float volume, Vector3 src, Vector3 self, sound_tag tag = 0, audio_type type = e_sound);
        //--
        bool  PauseAudio(const std::string& name, sound_tag tag = 0); //todo
        // globals - use in case of pausegame
        bool  PauseAudio(void);   // todo
        bool  RestartAudio(void); // todo
        //--
        bool  SetPlayBackSpeed(float speed, const char*  name);       // todo
        bool  SetPlayBackSpeed(float speed, const std::string& name); // todo
        //--
        bool  RemoveAudio(const char* name, audio_type type = e_sound);        // todo
        bool  RemoveAudio(const std::string& name, audio_type type = e_sound); // todo
        /**/
    private:
        playingSound       playingSounds;
        soundMap           sounds;
        //
        musicMap           musicNames;
        MusicPLaying       playingMusics;
};




/* -> loop
    s = sound
    s_copy[i] = LoadSoundAlias(s)
    for (s_copy) {
        play(s_copy)
        if (s_copy == end)
            unload(s_copy)
    }
    undload(s)
*/

// please don't juge pew.mp3
// also if you to test the music, just add `music` to assets/audio
// and drop some mp3 in there
// my recomandation - 
// - Aphex Twin - Xtal
// - Backrooms - Still Life (Saxrooms Cover) - Nick Zoulek
// - Dan Mason ダン·メイソン - Miami Virtual 2.0 - 01 お帰りなさい​!​!

#endif