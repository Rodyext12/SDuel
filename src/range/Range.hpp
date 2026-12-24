// The shooting range sensitivity test.
#ifndef SD_RANGE_RANGE_HPP
#define SD_RANGE_RANGE_HPP

#include "../core/types.hpp"

void StartRange();
void RangeOnShot();
void UpdateRange(float dt);
void DrawRangeMarker(const Camera3D& cam);
void DrawRangeHUD(int sw, int sh, float scopeA);

bool RangeFinished();  // the results screen is showing

#endif
