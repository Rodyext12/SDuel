// The Blender rifle, knife and charm models: loading them, skin textures and shaders, and menu previews.

#include "WeaponModels.hpp"

#include "../core/Utils.hpp"

#include <algorithm>
#include <map>

// The menu previews render into textures; if the menu is clipping (scissor) at the time, that clip has to be
// switched off while rendering and put back after. raylib can't read it back, so we ask OpenGL directly.
#if defined(_WIN32)
#define BB_GLAPI __stdcall
#else
#define BB_GLAPI
#endif
extern "C" {
unsigned char BB_GLAPI glIsEnabled(unsigned int cap);
// kai: raylib won't give us these, so we ask OpenGL ourselves. a little cursed. works though.
void BB_GLAPI glGetIntegerv(unsigned int pname, int* data);
void BB_GLAPI glEnable(unsigned int cap);
void BB_GLAPI glDisable(unsigned int cap);
void BB_GLAPI glScissor(int x, int y, int width, int height);
}
static const unsigned int GL_SCISSOR_BOX_ = 0x0C10, GL_SCISSOR_TEST_ = 0x0C11;

// --- Models, skin textures and shaders ---
// One .glb per part. The ones that move (bolt, magazine) and the ones that change colour (painted parts,
// scope tube) are separate files so the game can move and colour them on their own.
enum Part { SNIPER_BODY, SNIPER_FRAME, SNIPER_SCOPE, SNIPER_BOLT, SNIPER_MAG, KNIFE_BLADE, KNIFE_PARTS, PART_COUNT };
static const char* PART_FILE[PART_COUNT] = {"sniper_body", "sniper_frame", "sniper_scope", "sniper_bolt", "sniper_mag",
                                            "knife_blade", "knife_parts"};

static Model parts[PART_COUNT];
static std::vector<Color> baseColour[PART_COUNT];  // each material's colour as loaded (drawing changes the live one)
static bool loaded = false;

// Skin textures, made once per skin (Blender image + wear + pattern) and kept.
static std::map<uint64_t, Texture2D> skinTextures;

// Painted parts use this shader: glowing paint (the image's alpha) ignores the shading and pulses, and
// Legendary skins get a band of light sweeping along the weapon.
static Shader skinShader{};
static bool skinShaderOk = false;
static int locTime = -1, locShimmer = -1;
static const char* SKIN_FS = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float time;
uniform float shimmer;
out vec4 finalColor;
void main() {
    vec4 t = texture(texture0, fragTexCoord);
    float glow = clamp((1.0 - t.a) * 2.0, 0.0, 1.0);
    vec3 lit = t.rgb * colDiffuse.rgb * fragColor.rgb;
    float pulse = 0.5 + 0.5 * sin(time * 3.0);
    vec3 c = mix(lit, t.rgb * colDiffuse.rgb * (1.1 + 0.3 * pulse), glow);
    float band = fract(fragTexCoord.x * 0.8 - fragTexCoord.y * 0.3 - time * 0.35);
    c += vec3(0.32) * smoothstep(0.07, 0.0, abs(band - 0.5)) * shimmer;
    finalColor = vec4(c, 1.0);
}
)";

// Charms: material colours times the "Shade" vertex colour; parts with Shade alpha 0.5 glow and pulse.
static Model charmModels[CHARMS_N];
static bool charmsLoaded = false;
static Shader charmShader{};
static bool charmShaderOk = false;
static int locCharmTime = -1;
static const char* CHARM_FS = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float time;
out vec4 finalColor;
void main() {
    vec3 base = texture(texture0, fragTexCoord).rgb * colDiffuse.rgb;
    float glow = fragColor.a < 0.9 ? 1.0 : 0.0;
    float pulse = 0.5 + 0.5 * sin(time * 3.0);
    vec3 c = mix(base * fragColor.rgb, base * (1.15 + 0.35 * pulse) + vec3(0.06), glow);
    finalColor = vec4(c, 1.0);
}
)";

// Menu previews: each skin's model rendered into a texture once (Legendary ones every frame, for the shimmer).
struct Preview { RenderTexture2D rt; bool drawn; };
static std::map<uint64_t, Preview> previews;

static float LinearToSrgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * powf(c, 1 / 2.4f) - 0.055f; }

// glTF stores colours in linear light; the game draws in sRGB. Without this the models look too dark.
static void FixColours(Model& m) {
    for (int i = 0; i < m.materialCount; i++) {
        Color& c = m.materials[i].maps[MATERIAL_MAP_DIFFUSE].color;
        c.r = (unsigned char)(LinearToSrgb(c.r / 255.f) * 255.f + 0.5f);
        c.g = (unsigned char)(LinearToSrgb(c.g / 255.f) * 255.f + 0.5f);
        c.b = (unsigned char)(LinearToSrgb(c.b / 255.f) * 255.f + 0.5f);
    }
}

static std::string FindModelsFolder() {
    const std::string tries[] = {"assets/models/", std::string(GetApplicationDirectory()) + "assets/models/"};
    for (const std::string& dir : tries)
        if (FileExists((dir + "sniper_body.glb").c_str())) return dir;
    return "";
}

// --- Loading ---
bool LoadWeaponModels() {
    const std::string dir = FindModelsFolder();
    if (dir.empty()) {
        TraceLog(LOG_WARNING, "Weapon models not found (assets/models); using the built-in drawn weapons.");
        return false;
    }
    for (int p = 0; p < PART_COUNT; p++) {
        const std::string path = dir + PART_FILE[p] + ".glb";
        if (!FileExists(path.c_str())) { UnloadWeaponModels(); return false; }
        parts[p] = LoadModel(path.c_str());
        if (parts[p].meshCount == 0) { UnloadWeaponModels(); return false; }
        FixColours(parts[p]);
        baseColour[p].clear();
        for (int i = 0; i < parts[p].materialCount; i++) baseColour[p].push_back(parts[p].materials[i].maps[MATERIAL_MAP_DIFFUSE].color);
    }
    skinShader = LoadShaderFromMemory(nullptr, SKIN_FS);
    skinShaderOk = IsShaderValid(skinShader) && skinShader.id != rlGetShaderIdDefault();
    if (skinShaderOk) {
        locTime = GetShaderLocation(skinShader, "time");
        locShimmer = GetShaderLocation(skinShader, "shimmer");
    } else {
        TraceLog(LOG_WARNING, "Skin shader failed to compile; skins will draw without glow.");
    }
    loaded = true;

    // Charms live in their own folder next to the models.
    const std::string charmDir = dir.substr(0, dir.size() - std::string("models/").size()) + "charms/";
    charmsLoaded = true;
    for (int i = 0; i < CHARMS_N; i++) {
        const std::string path = charmDir + CHARMS[i].file + ".glb";
        charmModels[i] = FileExists(path.c_str()) ? LoadModel(path.c_str()) : Model{};
        if (charmModels[i].meshCount == 0) { charmsLoaded = false; continue; }
        FixColours(charmModels[i]);
    }
    if (!charmsLoaded) TraceLog(LOG_WARNING, "Some charm models are missing (assets/charms); those charms draw as a simple tag.");
    charmShader = LoadShaderFromMemory(nullptr, CHARM_FS);
    charmShaderOk = IsShaderValid(charmShader) && charmShader.id != rlGetShaderIdDefault();
    if (charmShaderOk) {
        locCharmTime = GetShaderLocation(charmShader, "time");
        for (Model& m : charmModels)
            for (int k = 0; k < m.materialCount; k++) m.materials[k].shader = charmShader;
    }
    return true;
}

void UnloadWeaponModels() {
    for (Model& m : parts)
        if (m.meshCount > 0) { UnloadModel(m); m = Model{}; }
    for (auto& kv : skinTextures) UnloadTexture(kv.second);
    skinTextures.clear();
    for (auto& kv : previews) UnloadRenderTexture(kv.second.rt);
    previews.clear();
    if (skinShaderOk) UnloadShader(skinShader);
    skinShaderOk = false;
    for (Model& m : charmModels) {
        if (m.meshCount == 0) continue;
        for (int k = 0; k < m.materialCount; k++) m.materials[k].shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()};
        UnloadModel(m);
        m = Model{};
    }
    if (charmShaderOk) UnloadShader(charmShader);
    charmShaderOk = false;
    charmsLoaded = false;
    loaded = false;
}

bool WeaponModelsLoaded() { return loaded; }

// --- Drawing the weapons ---
static uint64_t SkinKey(const Skin* skin, int weapon) {
    return skin ? ((uint64_t)(skin->cat + 1) << 40) | ((uint64_t)(uint32_t)(skin->pattern & 1) << 32) |
                      (uint64_t)(skin->wear * 1000) | ((uint64_t)weapon << 62)
                : (uint64_t)weapon;
}

static Texture2D SkinTexture(const Skin* skin, int weapon) {
    const uint64_t key = SkinKey(skin, weapon);
    auto it = skinTextures.find(key);
    if (it != skinTextures.end()) return it->second;
    Image img = skin ? MakeSkinImage(skin) : GenImageColor(4, 4, SkinColorAt(nullptr, weapon, 0, 0));
    if (!skinShaderOk) ImageAlphaClear(&img, BLANK, 0);  // no glow without the shader, and keep it opaque
    if (!skinShaderOk) ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    const Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps((Texture2D*)&tex);
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);  // smooth up close, no shimmering pixels far away
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    skinTextures[key] = tex;
    return tex;
}

// Draw a part at the current transform plus an offset. On painted parts (body, magazine, blade) the white
// "Paint" material shows the skin texture, multiplied by paintTint. tint colours the whole part (scope tube).
static void DrawPart(Part p, Vector3 offset, const Skin* skin, int weapon, Color paintTint = WHITE, Color tint = WHITE) {
    const bool paintable = p == SNIPER_BODY || p == SNIPER_MAG || p == KNIFE_BLADE;
    const Model& m = parts[p];
    const Matrix at = MatrixTranslate(offset.x, offset.y, offset.z);
    for (int i = 0; i < m.meshCount; i++) {
        // A Material only points at its colour and texture, so these changes go into the model itself. That's fine as
        // long as every draw starts again from the colour it was loaded with, instead of tinting the last tint.
        const int mi = m.meshMaterial[i];
        Material& mat = m.materials[mi];
        Color c = baseColour[p][mi];
        if (paintable && c.r > 225 && c.g > 225 && c.b > 225) {  // the white "Paint" material (raylib doesn't keep names)
            mat.maps[MATERIAL_MAP_DIFFUSE].texture = SkinTexture(skin, weapon);
            c = paintTint;
            if (skinShaderOk) {
                mat.shader = skinShader;
                const float t = (float)GetTime(), shimmer = (skin && CATALOG[skin->cat].rarity == LEGENDARY) ? 1.f : 0.f;
                SetShaderValue(skinShader, locTime, &t, SHADER_UNIFORM_FLOAT);
                SetShaderValue(skinShader, locShimmer, &shimmer, SHADER_UNIFORM_FLOAT);
            }
        }
        mat.maps[MATERIAL_MAP_DIFFUSE].color = {(unsigned char)(c.r * tint.r / 255), (unsigned char)(c.g * tint.g / 255),
                                                (unsigned char)(c.b * tint.b / 255), c.a};
        DrawMesh(m.meshes[i], mat, at);
    }
}

void DrawSniperModel(const Skin* skin, Vector3 boltPos, Vector3 magPos, Color scopeTint) {
    DrawPart(SNIPER_BODY, {0, 0, 0}, skin, W_SNIPER);
    DrawPart(SNIPER_FRAME, {0, 0, 0}, skin, W_SNIPER);
    DrawPart(SNIPER_SCOPE, {0, 0, 0}, skin, W_SNIPER, WHITE, scopeTint);
    DrawPart(SNIPER_BOLT, boltPos, skin, W_SNIPER);
    DrawPart(SNIPER_MAG, magPos, skin, W_SNIPER, {204, 204, 204, 255});  // the magazine is a bit darker, like before
}

void DrawKnifeModelMesh(const Skin* skin) {
    DrawPart(KNIFE_BLADE, {0, 0, 0}, skin, W_KNIFE);
    DrawPart(KNIFE_PARTS, {0, 0, 0}, skin, W_KNIFE);
}

// Third person: turn the first-person model around (it points down -z, other players aim down +z).
void DrawSniperThirdPerson() {
    rlPushMatrix();
    rlTranslatef(-0.12f, 0.02f, -0.25f);
    rlRotatef(180, 0, 1, 0);
    rlScalef(0.95f, 0.95f, 0.95f);
    DrawSniperModel(nullptr, {0.05f, 0.025f, -0.78f}, {0, -0.085f, -0.86f}, {34, 35, 39, 255});
    rlPopMatrix();
}

void DrawKnifeThirdPerson() {
    rlPushMatrix();
    rlTranslatef(-0.25f, 0.f, 0.58f);
    rlRotatef(180, 0, 1, 0);
    DrawKnifeModelMesh(nullptr);
    rlPopMatrix();
}

// --- Charms ---
bool CharmModelsLoaded() { return charmsLoaded; }

void DrawCharmModel(int cat) {
    if (cat < 0 || cat >= CHARMS_N) return;
    const Model& m = charmModels[cat];
    if (m.meshCount == 0) {   // no model: a little tag in the charm's colour
        DrawCube({0, -0.028f, 0}, 0.024f, 0.036f, 0.004f, CHARMS[cat].color);
        return;
    }
    if (charmShaderOk) {
        const float t = (float)GetTime();
        SetShaderValue(charmShader, locCharmTime, &t, SHADER_UNIFORM_FLOAT);
    }
    for (int i = 0; i < m.meshCount; i++) DrawMesh(m.meshes[i], m.materials[m.meshMaterial[i]], MatrixIdentity());
}

bool DrawCharmPreview(int cat, Rectangle r) {
    if (!loaded || cat < 0 || cat >= CHARMS_N || r.width < 4 || r.height < 4) return false;
    const int w = std::min(320, (int)(r.width * 1.5f)), h = std::min(320, (int)(r.height * 1.5f));
    const uint64_t key = (1ull << 63) | ((uint64_t)cat << 40) | ((uint64_t)w << 20) | (uint64_t)h;
    Preview& pv = previews[key];
    if (pv.rt.id == 0) { pv.rt = LoadRenderTexture(w, h); pv.drawn = false; SetTextureFilter(pv.rt.texture, TEXTURE_FILTER_BILINEAR); }
    const bool animated = CHARMS[cat].rarity >= EPIC;   // their glow pulses
    if (!pv.drawn || animated) {
        rlDrawRenderBatchActive();
        int box[4] = {0, 0, 0, 0};
        const bool clipped = glIsEnabled(GL_SCISSOR_TEST_) != 0;
        if (clipped) { glGetIntegerv(GL_SCISSOR_BOX_, box); glDisable(GL_SCISSOR_TEST_); }
        // A three-quarter view from a little above, the whole charm (about 6 cm tall) in frame.
        Camera3D cam{};
        cam.target = {0, -0.031f, 0};
        cam.position = {0.13f, 0.02f, 0.26f};
        cam.up = {0, 1, 0};
        cam.fovy = 0.068f * std::max(1.f, (float)h / w);
        cam.projection = CAMERA_ORTHOGRAPHIC;
        BeginTextureMode(pv.rt);
        ClearBackground(BLANK);
        BeginMode3D(cam);
        DrawCharmModel(cat);
        EndMode3D();
        EndTextureMode();
        if (clipped) { glEnable(GL_SCISSOR_TEST_); glScissor(box[0], box[1], box[2], box[3]); }
        pv.drawn = true;
    }
    const float fit = std::min(r.width / w, r.height / h);
    const Rectangle dst{r.x + (r.width - w * fit) / 2, r.y + (r.height - h * fit) / 2, w * fit, h * fit};
    DrawTexturePro(pv.rt.texture, {0, 0, (float)w, (float)-h}, dst, {0, 0}, 0, WHITE);
    return true;
}

// --- Menu previews ---
// The real model with its skin, seen from the side.
bool DrawWeaponPreview(const Skin* skin, int weapon, Rectangle r) {
    if (!loaded || r.width < 4 || r.height < 4) return false;
    // Render a bit sharper than the box it's shown in, within reason.
    const int w = std::min(640, (int)(r.width * 1.5f)), h = std::min(320, (int)(r.height * 1.5f));
    const uint64_t key = SkinKey(skin, weapon) ^ ((uint64_t)w << 20) ^ ((uint64_t)h << 8);
    Preview& pv = previews[key];
    if (pv.rt.id == 0) { pv.rt = LoadRenderTexture(w, h); pv.drawn = false; SetTextureFilter(pv.rt.texture, TEXTURE_FILTER_BILINEAR); }
    const bool animated = skin && CATALOG[skin->cat].rarity == LEGENDARY;
    if (!pv.drawn || animated) {
        rlDrawRenderBatchActive();
        int box[4] = {0, 0, 0, 0};
        const bool clipped = glIsEnabled(GL_SCISSOR_TEST_) != 0;
        if (clipped) { glGetIntegerv(GL_SCISSOR_BOX_, box); glDisable(GL_SCISSOR_TEST_); }

        // Side view from the right: the muzzle (or the blade's tip) points right. Fit the weapon into the box.
        const bool rifle = weapon == W_SNIPER;
        const float cz = rifle ? -0.98f : -0.123f, cy = rifle ? -0.015f : 0.f;
        const float len = rifle ? 1.48f : 0.5f, tall = rifle ? 0.37f : 0.115f;
        const float aspect = (float)w / h;
        Camera3D cam{};
        cam.position = {3.f, cy, cz};
        cam.target = {0.f, cy, cz};
        cam.up = {0, 1, 0};
        cam.fovy = std::max(tall, len / aspect) * 1.06f;
        cam.projection = CAMERA_ORTHOGRAPHIC;

        BeginTextureMode(pv.rt);
        ClearBackground(BLANK);
        BeginMode3D(cam);
        if (rifle) DrawSniperModel(skin, {0.05f, 0.025f, -0.78f}, {0, -0.085f, -0.86f}, {34, 35, 39, 255});
        else DrawKnifeModelMesh(skin);
        EndMode3D();
        EndTextureMode();

        if (clipped) { glEnable(GL_SCISSOR_TEST_); glScissor(box[0], box[1], box[2], box[3]); }
        pv.drawn = true;
    }
    // Render textures come out upside down, hence the negative height.
    const float fit = std::min(r.width / w, r.height / h);
    const Rectangle dst{r.x + (r.width - w * fit) / 2, r.y + (r.height - h * fit) / 2, w * fit, h * fit};
    DrawTexturePro(pv.rt.texture, {0, 0, (float)w, (float)-h}, dst, {0, 0}, 0, WHITE);
    return true;
}
