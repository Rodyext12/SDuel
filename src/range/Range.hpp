// The shooting range sensitivity test.
#ifndef BB_RANGE_RANGE_HPP
#define BB_RANGE_RANGE_HPP

#include "../core/types.hpp"

void StartRange();                                  // leave any online game and go to the range
void RangeOnShot();                                 // you fired (counts shots for the accuracy score)
void UpdateRange(float dt);                         // every frame in the range: input, targets, measuring flicks
void DrawRangeMarker(const Camera3D& cam);          // the pulsing ring at the current target's feet
void DrawRangeHUD(int sw, int sh, float scopeA);    // progress bar, results screen (scopeA: how far the scope is up)

bool RangeFinished();  // the results screen is showing

#endif
