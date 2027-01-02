#include "AudioManager.hpp"


AudioManager::AudioManager(void)  {}

AudioManager::~AudioManager(void) {}

bool AudioManager::Init(void) {
    InitAudioDevice();
    //* usume that the audio device init in once cicle
    status = IsAudioDeviceReady();
    // use for 
    memset(&playingMusics[2], 0, sizeof(playingMusics[2]));
    return status;
}

//! DO NOT USE TO EDIT THE MUSIC
//* only use to get the music readtime and name
const pMusic&  AudioManager::GetCurrentMusic(void) const {
    if (!status) { return playingMusics[2]; }
    if (!IsMusicStreamPlaying(playingMusics[0].m)) { return playingMusics[2];}
    return playingMusics[0];
}

/*
*  call clean before closing raylib,
*  to be sure all music and audio be remove form memorry,
*  save to call event if init is not call
*/
void  AudioManager::Clean(void) {
    if (!status) { return; }
    for (Sound_data& s : playingSounds) {
        if (IsSoundValid(s.sound)) {
            UnloadSoundAlias(s.sound);
        }
    }
    soundMap_it it = sounds.begin();
    for ( ; it != sounds.end(); it++ ) {
        if (IsSoundValid(it->second)) {
            UnloadSound(it->second);
        }
    }
    for (pMusic& data : playingMusics) {
        if (IsMusicValid(data.m)) {
            StopMusicStream(data.m);
            UnloadMusicStream(data.m);
            memset(&data.m, 0, sizeof(data.m));
        }
    }
    // calling clear just to be sure
    // if somone call it twice we don't want a segfault... 
    sounds.clear();
    status = false;
    CloseAudioDevice();
}

/*
!    also need to add a chek so you can't add a audio while the audio is pause
*/

void  AudioManager::Update(void) {
    for (Sound_data& data : playingSounds) {
        //! add a check so you don't remove a sound while the game is pause
        if (IsSoundValid(data.sound) && (!IsSoundPlaying(data.sound) && 1 /* add !pause*/)) {
            UnloadSoundAlias(data.sound);
            // safety
            data.name = "";
            memset(&data.sound, 0, sizeof(data.sound));
        }
    }
    for (pMusic& data : playingMusics) {
        if (IsMusicValid(data.m)) {
            UpdateMusicStream(data.m);
            data.time = GetMusicTimePlayed(data.m);
            if (fadeMusic && data.time > data.total - fadeMusic) {
                //todo fade in and out
            }
            if (data.time > data.total - 0.2) {
                StopMusicStream(data.m);
                UnloadMusicStream(data.m);
                memset(&data, 0, sizeof(data));
            }
        }
    }
}

#include <dirent.h>

//! flac is not valid :c

static const char* const ValidMusicFormat[] = {
    "mp3", // work
    "wav", // not test
    "ogg", // not test
};



static bool isValidMusicFormat(const char* fileFormat) {
    if (!fileFormat || fileFormat[0] == 0) { return false; }
    for (int i = 0; i < SizeOfArray(ValidMusicFormat); i++) {
        if (std::strcmp(ValidMusicFormat[i], fileFormat) == 0) {
            return true;
        }
    }
    return false;
}

size_t  AudioManager::ImportMusic(const char* const fullPathFolder) {
    size_t total = 0;
    DIR* dir = opendir(fullPathFolder);
    if (dir == nullptr) {
        fprintf(stderr, "can't open dir:%s\n", strerror(errno));
        return 0;
    }
    dirent* p;
    do {
        p = readdir(dir);
        if (p == NULL) { break ; }
        const char* trunk = std::strrchr(p->d_name, '.');
        if (trunk && isValidMusicFormat(trunk + 1)) {
            char musicPath[PATH_MAX + 256];
            std::snprintf(musicPath, PATH_MAX + 256, "%s%c%s", fullPathFolder, FILESEP, p->d_name);
            MusicData m;
            m.musicPath = musicPath;
            m.n = 0;
            musicNames[p->d_name] = m;
            total++;
        }
    } while (1);
    closedir(dir);
    return total;
}

bool  AudioManager::StartMusic(void) {
    if (!status) { return false; }
    static int play = 0;
    if (musicNames.size() && !playingMusics[0].name) {
        musicMap_it it = musicNames.begin();
        //todo add shuffle
        int i = play;//GetRandomValue(0, musicNames.size() - 1);
        while (i) { it++; i--; }
        if (++play == musicNames.size()) { play = 0; }
        playingMusics[0].m = LoadMusicStream(it->second.musicPath.c_str());
        if (IsMusicValid(playingMusics[0].m)) {
            playingMusics[0].total = GetMusicTimeLength(playingMusics[0].m);
            playingMusics[0].name = it->first.c_str();
            PlayMusicStream(playingMusics[0].m);
        }
    }
    return false;
}


static bool AddSound(soundMap& sounds, const char* path, const std::string& name) {
    Sound s =  LoadSound(path);
    if (!IsSoundValid(s)) {
        fprintf(stderr, "faild to load:%s", path);
        return false;
    }
    sounds[name] = s;
    return true;
}

static bool AddMusic(musicMap& music, const char* path, const std::string& name) {
    MusicData m;
    m.musicPath = path;
    m.n = 0;
    music[name] = m;
    return true;
}

bool  AddAudio(const std::string& path, audio_type type) {
    return AddAudio(path.c_str(), type);
}

bool  AudioManager::AddAudio(const char*  path, audio_type type) {
    if (!status || !path) { return false; }
    const char* trunk = std::strrchr(path, FILESEP);
    std::string name = trunk ? trunk + 1 : path;
    bool success = false;
    if (type == e_sound) {
        success = AddSound(sounds, path, name);
    } else {
        success = AddMusic(musicNames, path, name);
    }
    return success;
}

static void UpdateAudioSound(Sound_data& s) {
    SetSoundVolume(s.sound, s.volume);
    SetSoundPitch(s.sound, s.pitch);
}


static bool AddSoundToMap(soundMap_it& it, playingSound& sounds, sound_tag tag, float volume) {
    for (Sound_data& data: sounds) {
        if (data.name.empty()) {
            data.name = it->first;
            data.sound = LoadSoundAlias(it->second);
            data.tag = tag;
            data.pan = 0;
            data.pitch = 1;
            data.volume = volume;
            PlaySound(data.sound);
            UpdateAudioSound(data);
            return true;
        }
    }
    return false;
}

static bool TrytoPlayMusic(const char* name, float volume, musicMap& validMusic, MusicPLaying& musicList) {
    musicMap_it it = validMusic.find(name);
    if (it == validMusic.end()) {
        return false;
    }
    if (!musicList[0].name) {
        musicList[0].m = LoadMusicStream(it->second.musicPath.c_str());
        if (IsMusicValid(musicList[0].m)) {
            musicList[0].total = GetMusicTimeLength(musicList[0].m);
            musicList[0].name = it->first.c_str();
            SetMusicVolume(musicList[0].m, volume);
            PlayMusicStream(musicList[0].m);
            return true;
        }
    }
    return false;
}

bool  AudioManager::PlayAudio(const std::string& name, float volume, sound_tag tag, audio_type type) {
    return PlayAudio(name.c_str(), volume, tag, type);
}

//* tag is ignore if you try to play music
bool  AudioManager::PlayAudio(const char* name, float volume, sound_tag tag, audio_type type) {
    if (type == e_sound) {
        soundMap_it it = sounds.find(name);
        if (it != sounds.end()) {
            return AddSoundToMap(it, playingSounds, tag, volume);
        }
    }
    return TrytoPlayMusic(name, volume, musicNames, playingMusics);
}


void  AudioManager::SetAudioVolume(const std::string& name, float volume, sound_tag tag, audio_type type) {
    if (type == e_sound) {
        for (Sound_data& s : playingSounds) {
            if (s.name == name && s.tag == tag) {
                s.volume = volume;
                UpdateAudioSound(s);
            }
        }
    } else {
        //todo for music, still have to make multiple music able to play at the same time
        //* like a prop radio in portal or other
    }
}

#include <assert.h>
void  SetAudioVolume3D(const std::string& name, float volume, Vector3 src, Vector3 self, sound_tag tag, audio_type type) {
    assert(!"i need somone smarter and better at codding to make this work");
}

