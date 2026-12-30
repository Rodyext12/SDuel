// The sniper rifle and knife models, made in Blender (assets/blender/weapons.blend, built by
// tools/blender/make_weapons.py) and loaded from assets/models/*.glb.
//
// The models use the same coordinates the first-person code animates: the rifle points down -z, the knife
// blade too. If the files are missing, WeaponModelsLoaded() is false and the old drawn weapons are used.
#ifndef BB_RENDER_WEAPONMODELS_HPP
#define BB_RENDER_WEAPONMODELS_HPP

#include "../core/types.hpp"
#include "../skins/Skins.hpp"

bool LoadWeaponModels();    // after InitWindow
void UnloadWeaponModels();
bool WeaponModelsLoaded();   // the .glb files were found and loaded

// Draw at the current rlgl transform, in first-person weapon space.
void DrawSniperModel(const Skin* skin, Vector3 boltPos, Vector3 magPos, Color scopeTint);
void DrawKnifeModelMesh(const Skin* skin);

// A side view of the real model with its skin, fitted into r (for the inventory, case reveal and HUD).
// Returns false if the models aren't loaded, so the caller can draw something else.
bool DrawWeaponPreview(const Skin* skin, int weapon, Rectangle r);

// Charms (assets/charms/*.glb, built by tools/blender/make_charms.py). Loaded with the weapons.
bool CharmModelsLoaded();
void DrawCharmModel(int cat);                     // at the current rlgl transform; the top of its ring is the origin, it hangs down -y
bool DrawCharmPreview(int cat, Rectangle r);      // a three-quarter view fitted into r; false if there's no model

// The same models held by other players (third person: they point down +z, toward where the player aims).
void DrawSniperThirdPerson();
void DrawKnifeThirdPerson();

#endif
