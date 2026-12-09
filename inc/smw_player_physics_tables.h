/* Generado por tools/extract_smw_player_physics.py. No editar. */
#ifndef SMW_PLAYER_PHYSICS_TABLES_H
#define SMW_PLAYER_PHYSICS_TABLES_H

#include <genesis.h>

extern const u16 smwPhysMarioAccel[124]; /* kHandlePlayerPhysics_MarioAccel */
extern const u8 smwPhysMaxSpeed[148]; /* kHandlePlayerPhysics_DATA_00D535 */
extern const u16 smwPhysSlopeTargetSpeed[17]; /* kHandlePlayerPhysics_DATA_00D5C9 */
extern const u16 smwPhysFriction[30]; /* kHandlePlayerPhysics_DATA_00D2CD */
extern const u8 smwPhysPMeterDelta[3]; /* kHandlePlayerPhysics_DATA_00D5EB */
extern const u8 smwPhysJumpSpeed[16]; /* kHandlePlayerPhysics_JumpHeightTable */
extern const u8 smwPhysGravity[10]; /* kHandlePlayerPhysics_DATA_00D7A5 */
extern const u8 smwPhysMaxFallSpeed[10]; /* kHandlePlayerPhysics_DATA_00D7AF */
extern const u8 smwPoseAnimSpeed[112]; /* kSetPlayerPose_AnimationSpeedTable */
extern const u8 smwSlopeSteepnessTileset0[106]; /* kSlopeSteepness_e5c8 */
extern const u8 smwPoseWalkingCount[4]; /* kSetPlayerPose_WalkingPoseCount, ROM $00DC78 */

#endif
