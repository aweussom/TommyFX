// SPDX-License-Identifier: GPL-3.0-or-later
// Airwindows.h - the Airwindows effects TommyFX uses, made by name. Each was compiled on its own with createEffectInstance renamed
// (CMakeLists.txt), for they all define the same global names.
#pragma once

#include <audioeffectx.h>

#include <memory>

#define TOMMY_AIRWINDOWS(X) X (kCathedral5) X (kGuitarHall2) X (Verbity2) X (kPlate140) X (kPlate240) X (kPlateA) X (kWoodRoom) X (ButterComp2) X (Galactic3)

#define TOMMY_DECLARE(n) AudioEffect* aw_create_##n (audioMasterCallback); void aw_copy_##n (AudioEffect& to, const AudioEffect& from);
TOMMY_AIRWINDOWS (TOMMY_DECLARE)
#undef TOMMY_DECLARE

namespace aw
{
/** On the heap: some hold more than a stack has room for. Not for the audio thread. */
#define TOMMY_MAKE(n) inline std::unique_ptr<AudioEffect> make_##n() { return std::unique_ptr<AudioEffect> (aw_create_##n (nullptr)); }
TOMMY_AIRWINDOWS (TOMMY_MAKE)
#undef TOMMY_MAKE
/** Copies one over another of the same kind (from make_<name>): allocates nothing. */
#define TOMMY_COPY(n) inline void copy_##n (AudioEffect& to, const AudioEffect& from) { aw_copy_##n (to, from); }
TOMMY_AIRWINDOWS (TOMMY_COPY)
#undef TOMMY_COPY
} // namespace aw
