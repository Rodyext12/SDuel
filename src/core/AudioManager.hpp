#ifndef BB_AUDIO_MANAGER_HPP
#define BB_AUDIO_MANAGER_HPP

#include "types.hpp"
#include <map>
#include <vector>


typedef std::map<std::string, Sound>                 soundMap;
typedef std::map<std::string, Sound>::iterator       soundMap_it;
typedef std::map<std::string, Sound>::const_iterator soundMap_Cit;
//
typedef std::vector<Sound>                           playingSound;

typedef std::map<std::string, Music>                 musicMap;
typedef std::map<std::string, Music>::iterator       musicMap_it;
typedef std::map<std::string, Music>::const_iterator musicMap_Cit;

# ifdef WIN32
#  define FILESEP '\\'
# else
#  define FILESEP '/'
# endif


typedef enum  {
    e_sound = 1,
    e_music = 2,
}  audio_type;

class AudioManager {
    /*
    * if i understand well, you have to copy the sound before playing so it can
    * overlap, and not lose the original,
    * for music you don't have this problem because you don't play 2 music at the same time
    */
    public:
        /**/
        AudioManager();
        ~AudioManager();
        void  Clean(void);
        //--
        bool  AddAudio(const char*  path, audio_type type);
        bool  AddAudio(std::string& path, audio_type type);
        //--
        bool  PlayAudio(const char*  name, audio_type type);
        bool  PlayAudio(std::string& name, audio_type type);
        //--
        bool  RemoveAudio(const char*  path, audio_type type);
        bool  RemoveAudio(std::string& path, audio_type type);
        /**/
    private:
        playingSound       playingSounds;
        soundMap           sounds;
    public:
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



#endif