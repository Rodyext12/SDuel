#include "AudioManager.hpp"


AudioManager::AudioManager(void)  {}

AudioManager::~AudioManager(void) {}


/*
*  call clean before closing raylib,
*  to be sure all music and audio be remove form memorry
*/
void  AudioManager::Clean(void) {
    for (Sound& s : playingSounds) {
        if (IsSoundValid(s)) {
            UnloadSoundAlias(s);
            memset(&s, 0, sizeof(s));
        }
    }
    soundMap_it it = sounds.begin();
    for ( ; it != sounds.end(); it++ ) {
        if (IsSoundValid(it->second)) {
            
            UnloadSound(it->second);
        }
    }
}