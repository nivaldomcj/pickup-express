// Call counters for our Cc.dll exports, by the x87 precision control in
// force at the call (24-, 53- or 64-bit). Written at process exit to the file
// named by the CC_PROBE environment variable; nothing is written without it.
// Tells which functions the game uses and at which FPU precision it runs
// (docs/port/cc-replacement.md, "Probe").
#pragma once

#define CC_PROBE_LIST(X)                                                                                           \
    X(Mat3MulMat3, "Cc3Matrix::operator*(Cc3Matrix&)")                                                            \
    X(Mat3Assign, "Cc3Matrix::operator=")                                                                         \
    X(Mat3Inverse, "Cc3Matrix::operator!")                                                                        \
    X(Mat3Invert, "Cc3Matrix::Invert")                                                                            \
    X(Mat3Identity, "Cc3Matrix::Identity")                                                                        \
    X(Mat3MultiplyRow, "Cc3Matrix::MultiplyRow")                                                                  \
    X(Mat3AddRow, "Cc3Matrix::AddRow")                                                                            \
    X(Mat3SetRow, "Cc3Matrix::SetRow")                                                                            \
    X(Mat3SetCol, "Cc3Matrix::SetCol")                                                                            \
    X(Mat3Transpose, "Cc3Matrix::Transpose")                                                                      \
    X(Mat3MulVec, "Cc3Matrix::operator*(CcCoord3d&)")                                                             \
    X(Mat3OrthoNormalize, "Cc3Matrix::OrthoNormalize")                                                            \
    X(CoordChangeBaseSRT, "CcCoord3d::ChangeBase(CcSRT*)")                                                        \
    X(CoordChangeBaseRot, "CcCoord3d::ChangeBase(CcMatrixRot*)")                                                  \
    X(CoordRotateByVector, "CcCoord3d::RotateByVector")                                                           \
    X(RotAssign, "CcMatrixRot::operator=")                                                                        \
    X(RotReset, "CcMatrixRot::Reset")                                                                             \
    X(RotFastNormalize, "CcMatrixRot::FastNormalize")                                                             \
    X(RotScaleBy, "CcMatrixRot::ScaleBy")                                                                         \
    X(RotScaleTo, "CcMatrixRot::ScaleTo")                                                                         \
    X(RotX, "CcMatrixRot::RotateByXAxis")                                                                         \
    X(RotY, "CcMatrixRot::RotateByYAxis")                                                                         \
    X(RotZ, "CcMatrixRot::RotateByZAxis")                                                                         \
    X(RotByAxisRot, "CcMatrixRot::RotateByAxisRot")                                                               \
    X(RotByVector, "CcMatrixRot::RotateByVector")                                                                 \
    X(RotByMatrixRot, "CcMatrixRot::RotateByMatrixRot")                                                           \
    X(RotConvertToBase, "CcMatrixRot::ConvertToBase")                                                             \
    X(RotFromAxisRot, "CcMatrixRot::FromAxisRot")                                                                 \
    X(RotFromAxisRotScaled, "CcMatrixRot::FromAxisRot(scaled)")                                                   \
    X(RotFromQuat, "CcMatrixRot::FromQuat")                                                                       \
    X(RotFromQuatScaled, "CcMatrixRot::FromQuat(scaled)")                                                         \
    X(RotInvert, "CcMatrixRot::Invert")                                                                           \
    X(RotOrthoNormalize, "CcMatrixRot::OrthoNormalize")                                                           \
    X(RotGetAxisRotation, "CcMatrixRot::GetAxisRotation")                                                         \
    X(RotInverse, "CcMatrixRot::operator~")                                                                       \
    X(RotAssignMat3, "CcMatrixRot::operator=(Cc3Matrix&)")                                                        \
    X(RotEqual, "CcMatrixRot::operator==")                                                                        \
    X(RotTranspose, "CcMatrixRot::Transpose")                                                                     \
    X(AxisCtor, "CcAxisRot::CcAxisRot")                                                                           \
    X(AxisAssign, "CcAxisRot::operator=")                                                                         \
    X(AxisSet, "CcAxisRot::Set")                                                                                  \
    X(AxisFromDirection, "CcAxisRot::FromDirection")                                                              \
    X(AxisFromMatrixRot, "CcAxisRot::FromMatrixRot")                                                              \
    X(SRTAssign, "CcSRT::operator=")                                                                              \
    X(SRTAssignMat3, "CcSRT::operator=(Cc3Matrix&)")                                                              \
    X(SRTCopyMatrixRot, "CcSRT::CopyMatrixRot")                                                                   \
    X(SRTInherit, "CcSRT::InheritParentSRT(CcSRT&)")                                                              \
    X(SRTInheritRot, "CcSRT::InheritParentSRT(CcMatrixRot&)")                                                     \
    X(QuatAssign, "CcQuaternion::operator=")                                                                      \
    X(QuatReset, "CcQuaternion::Reset")                                                                           \
    X(QuatSet, "CcQuaternion::Set")                                                                               \
    X(QuatApply, "CcQuaternion::ApplyQuaternion")                                                                 \
    X(QuatNormalize, "CcQuaternion::Normalize")                                                                   \
    X(QuatToMatrix, "CcQuaternion::TransformToMatrix")                                                            \
    X(QuatScaled, "CcQuaternion::operator*(float)")                                                               \
    X(QuatAdd, "CcQuaternion::operator+")                                                                         \
    X(QuatMix, "CcQuaternion::Mix")                                                                               \
    X(QuatDot, "CcQuaternion::operator*(CcQuaternion&)")                                                          \
    X(QuatFromMatrix, "CcQuaternion::FromMatrix")                                                                 \
    X(OdeCtor, "CcODE::CcODE")                                                                                    \
    X(OdeCopyCtor, "CcODE::CcODE(const CcODE&)")                                                                  \
    X(OdeAssign, "CcODE::operator=")                                                                              \
    X(OdeEuler, "CcODE::EulerODE")                                                                                \
    X(OdeRunge, "CcODE::RungeODE")                                                                                \
    X(RbCtor, "CcRigidBody::CcRigidBody")                                                                         \
    X(RbCopyCtor, "CcRigidBody::CcRigidBody(const CcRigidBody&)")                                                 \
    X(RbAssign, "CcRigidBody::operator=")                                                                         \
    X(RbResetForce, "CcRigidBody::ResetForceAndTorque")                                                           \
    X(RbAddBlock, "CcRigidBody::AddMassiveBlock")                                                                 \
    X(RbAddParticle, "CcRigidBody::AddMassiveParticle")                                                           \
    X(RbPostODE, "CcRigidBody::PostODE")                                                                          \
    X(RbDerive, "CcRigidBody::Derive")                                                                            \
    X(RbCalcAux, "CcRigidBody::CalcAuxiliary")                                                                    \
    X(RbForceOnly, "CcRigidBody::ApplyForceOnly")                                                                 \
    X(RbTorqueOnly, "CcRigidBody::ApplyTorqueOnly")                                                               \
    X(RbForce, "CcRigidBody::ApplyForce")                                                                         \
    X(RbImpulse, "CcRigidBody::ApplyImpulse")                                                                     \
    X(RbPointVel, "CcRigidBody::GetPointVel")                                                                     \
    X(RbStaticCollision, "CcRigidBody::StaticCollision")                                                          \
    X(ConCtor, "CcConstraint::CcConstraint")                                                                      \
    X(ConClear, "CcConstraint::~CcConstraint / ClearPlanes")                                                      \
    X(ConAssign, "CcConstraint::operator=")                                                                       \
    X(ConAddPlane, "CcConstraint::AddPlane")                                                                      \
    X(ConAttemptMove, "CcConstraint::AttemptMove")                                                                \
    X(PlaneCtor, "CcConstraintPlane::CcConstraintPlane")                                                          \
    X(PlaneDtor, "CcConstraintPlane::~CcConstraintPlane")                                                         \
    X(PlaneAssign, "CcConstraintPlane::operator=")                                                                \
    X(PlaneOverrides, "CcConstraintPlane::Overrides")                                                             \
    X(LineCtor, "PhLine::PhLine")                                                                                 \
    X(LineAssign, "PhLine::operator=")                                                                            \
    X(LineBspCollision, "PhLine::GetBspCollision")                                                                \
    X(LinePortalBspCollision, "PhLine::GetPortalBspCollision")                                                    \
    X(LineTraceBspNode, "PhLine::TraceBspNode")                                                                   \
    X(SphereCtor, "PhSphere::PhSphere")                                                                           \
    X(SphereCopyCtor, "PhSphere::PhSphere(const PhSphere&)")                                                      \
    X(SphereDtor, "PhSphere::~PhSphere")                                                                          \
    X(SphereAssign, "PhSphere::operator=")                                                                        \
    X(SphereSphere, "PhSphere::GetCollision(PhSphere&)")                                                          \
    X(SphereTriangle, "PhSphere::GetCollision(v0, v1, v2, n)")                                                    \
    X(SphereLine, "PhSphere::GetCollision(PhLine&)")                                                              \
    X(SphereObb, "PhSphere::GetCollision(PhOBB&)")                                                                \
    X(SphereObbFree, "PhSphere::GetCollisionAndFree")                                                             \
    X(SphereBspCollision, "PhSphere::GetBspCollision")                                                            \
    X(SpherePolyList, "PhSphere::GetPolyList")                                                                    \
    X(SphereTraceBspNode, "PhSphere::TraceBspNode")                                                               \
    X(ObbCtor, "PhOBB::PhOBB")                                                                                    \
    X(ObbCopyCtor, "PhOBB::PhOBB(const PhOBB&)")                                                                  \
    X(ObbDtor, "PhOBB::~PhOBB")                                                                                   \
    X(ObbAssign, "PhOBB::operator=")                                                                              \
    X(ObbClearPolyList, "PhOBB::ClearPolyList")                                                                   \
    X(ObbBspCollision, "PhOBB::GetBspCollision")                                                                  \
    X(ObbLine, "PhOBB::GetCollision(PhLine&, bool)")                                                              \
    X(ObbObb, "PhOBB::GetCollision(PhOBB&)")                                                                      \
    X(ObbRough, "PhOBB::GetRoughCollision")                                                                       \
    X(ObbObbFree, "PhOBB::GetCollisionAndFree")                                                                   \
    X(ObbPolyList, "PhOBB::GetPolyList")                                                                          \
    X(ObbTraceBspNode, "PhOBB::TraceBspNode")                                                                     \
    X(PolyListCtor, "PhCollidedPolyList::PhCollidedPolyList")                                                     \
    X(PolyListCopyCtor, "PhCollidedPolyList::PhCollidedPolyList(const&)")                                         \
    X(PolyListDtor, "PhCollidedPolyList::~PhCollidedPolyList")                                                    \
    X(PolyListAssign, "PhCollidedPolyList::operator=")                                                            \
    X(PolyListNew, "PhCollidedPolyList::operator new")                                                            \
    X(PolyListDelete, "PhCollidedPolyList::operator delete")                                                      \
    X(PolyListNextPoly, "PhCollidedPolyList::GetNextPoly")                                                        \
    X(PolyListAvgNormal, "PhCollidedPolyList::GetAvgNormal")                                                      \
    X(PolyListSegment, "PhCollidedPolyList::GetCollision(a, b)")                                                  \
    X(PolyListObb, "PhCollidedPolyList::GetCollision(PhOBB&, bool)")                                              \
    X(PolyListObbFree, "PhCollidedPolyList::GetCollisionAndFree")                                                 \
    X(PolyListBestFree, "PhCollidedPolyList::GetCollisionAndBestFree")                                            \
    X(PolyListPlaneFree, "PhCollidedPolyList::GetPlaneCollisionAndFree")                                          \
    X(PolyCtor, "PhCollidedPoly::PhCollidedPoly")                                                                 \
    X(PolyCtorList, "PhCollidedPoly::PhCollidedPoly(list)")                                                       \
    X(PolyCopyCtor, "PhCollidedPoly::PhCollidedPoly(const&)")                                                     \
    X(PolyDtor, "PhCollidedPoly::~PhCollidedPoly")                                                                \
    X(PolyAssign, "PhCollidedPoly::operator=")                                                                    \
    X(PolyNew, "PhCollidedPoly::operator new")                                                                    \
    X(PolyDelete, "PhCollidedPoly::operator delete")                                                              \
    X(PolyNext, "PhCollidedPoly::GetNext")                                                                        \
    X(PolySetList, "PhCollidedPoly::SetPolyList")                                                                 \
    X(PolyUnlink, "PhCollidedPoly::Unlink")                                                                       \
    X(RoomCtor, "PhCollidedRoom::PhCollidedRoom")                                                                 \
    X(RoomCtorList, "PhCollidedRoom::PhCollidedRoom(room, head)")                                                 \
    X(RoomCopyCtor, "PhCollidedRoom::PhCollidedRoom(const&)")                                                     \
    X(RoomDtor, "PhCollidedRoom::~PhCollidedRoom")                                                                \
    X(RoomAssign, "PhCollidedRoom::operator=")                                                                    \
    X(RoomNew, "PhCollidedRoom::operator new")                                                                    \
    X(RoomDelete, "PhCollidedRoom::operator delete")                                                              \
    X(RoomFromList, "PhCollidedRoom::GetRoomFromList")                                                            \
    X(RoomUnprocessed, "PhCollidedRoom::GetUnprocessedRoom")                                                      \
    X(PointCtor, "PhPoint::PhPoint")                                                                              \
    X(PointCopyCtor, "PhPoint::PhPoint(const&)")                                                                  \
    X(PointDtor, "PhPoint::~PhPoint")                                                                             \
    X(PointAssign, "PhPoint::operator=")                                                                          \
    X(EdgeCtor, "PhEdge::PhEdge")                                                                                 \
    X(EdgeCopyCtor, "PhEdge::PhEdge(const&)")                                                                     \
    X(EdgeDtor, "PhEdge::~PhEdge")                                                                                \
    X(EdgeAssign, "PhEdge::operator=")                                                                            \
    X(PolyCtorMesh, "PhPoly::PhPoly")                                                                             \
    X(PolyCopyCtorMesh, "PhPoly::PhPoly(const&)")                                                                 \
    X(PolyDtorMesh, "PhPoly::~PhPoly")                                                                            \
    X(PolyAssignMesh, "PhPoly::operator=")                                                                        \
    X(PolyInitialize, "PhPoly::Initialize")                                                                       \
    X(MeshCtor, "PhMesh::PhMesh")                                                                                 \
    X(MeshCopyCtor, "PhMesh::PhMesh(const&)")                                                                     \
    X(MeshDtor, "PhMesh::~PhMesh")                                                                                \
    X(MeshAssign, "PhMesh::operator=")                                                                            \
    X(MeshAddPoly, "PhMesh::AddPoly")                                                                             \
    X(MeshRefreshSrt, "PhMesh::RefreshSrt")                                                                       \
    X(MeshSegment, "PhMesh::GetCollision(a, d, world)")                                                           \
    X(MeshSphere, "PhMesh::GetCollision(p, r)")                                                                   \
    X(MeshBox, "PhMesh::GetCollision(CcSRT&)")                                                                    \
    X(MeshBoxList, "PhMesh::GetCollisionList")                                                                    \
    X(WorldCtor, "PhWorld::PhWorld")                                                                              \
    X(WorldCopyCtor, "PhWorld::PhWorld(const&)")                                                                  \
    X(WorldDtor, "PhWorld::~PhWorld")                                                                             \
    X(WorldAssign, "PhWorld::operator=")                                                                          \
    X(WorldAddMesh, "PhWorld::AddMesh")                                                                           \
    X(WorldSegment, "PhWorld::GetCollision(a, d)")                                                                \
    X(WorldSphere, "PhWorld::GetCollision(p, r)")                                                                 \
    X(WorldBox, "PhWorld::GetCollision(CcSRT&)")                                                                  \
    X(WorldBoxList, "PhWorld::GetCollisionList")                                                                  \
    X(CreatePhysMeshMesh, "CcMesh::CreatePhysMesh")                                                               \
    X(CreatePhysMeshObject, "CcObject::CreatePhysMesh")                                                           \
    X(StringCtor, "CcString::CcString")                                                                           \
    X(StringCtorStr, "CcString::CcString(const char*)")                                                           \
    X(StringCopyCtor, "CcString::CcString(const&)")                                                               \
    X(StringDtor, "CcString::~CcString")                                                                          \
    X(StringClear, "CcString::Clear")                                                                             \
    X(StringAssignStr, "CcString::operator=(const char*)")                                                        \
    X(StringAssign, "CcString::operator=(const&)")                                                                \
    X(StringAddStr, "CcString::operator+(const char*)")                                                           \
    X(StringAdd, "CcString::operator+(const&)")                                                                   \
    X(StringEqStr, "CcString::operator==(const char*)")                                                           \
    X(StringEq, "CcString::operator==(const&)")                                                                   \
    X(StringEqHash, "CcString::operator==(int)")                                                                  \
    X(StringGetString, "CcString::GetString")                                                                     \
    X(StringToChars, "CcString::operator const char*")                                                            \
    X(StringFormat, "CcString::Format")                                                                           \
    X(StringHash, "CcString::GetHashValue")                                                                       \
    X(StringToInt, "CcString::operator int")                                                                      \
    X(StringNotifyChange, "CcString::NotifyChange")                                                               \
    X(NameCtor, "CcName::CcName")                                                                                 \
    X(NameDtor, "CcName::~CcName")                                                                                \
    X(NameFree, "CcName::Free")                                                                                   \
    X(NameClear, "CcName::Clear")                                                                                 \
    X(NameSetName, "CcName::SetName")                                                                             \
    X(NameSetPrefix, "CcName::SetPrefix")                                                                         \
    X(NameAssign, "CcName::operator=")                                                                            \
    X(NameCmp, "CcName::Cmp")                                                                                     \
    X(NameEq, "CcName::operator==")                                                                               \
    X(NameCmpName, "CcName::CmpName")                                                                             \
    X(NameCmpPrefix, "CcName::CmpPrefix")                                                                         \
    X(NameGetName, "CcName::GetName")                                                                             \
    X(NameGetPrefix, "CcName::GetPrefix")                                                                         \
    X(NameIsVoid, "CcName::IsVoid")                                                                               \
    X(ReadHeaderAssign, "CcReadHeaderData::operator=")                                                            \
    X(ReadStreamCtor, "CcChunkReadStream::CcChunkReadStream(path)")                                               \
    X(ReadStreamCtorBig, "CcChunkReadStream::CcChunkReadStream(path, int)")                                       \
    X(ReadStreamDtor, "CcChunkReadStream::~CcChunkReadStream")                                                    \
    X(ReadStreamAssign, "CcChunkReadStream::operator=")                                                           \
    X(ReadStreamOpenChunk, "CcChunkReadStream::OpenChunk")                                                        \
    X(ReadStreamChunkLen, "CcChunkReadStream::ChunkLen")                                                          \
    X(ReadStreamCloseChunk, "CcChunkReadStream::CloseChunk")                                                      \
    X(ReadStreamChunksLeft, "CcChunkReadStream::ChunksLeft")                                                      \
    X(ReadStreamSkip, "CcChunkReadStream::Skip")                                                                  \
    X(ReadStreamSeekPos, "CcChunkReadStream::SeekPos")                                                            \
    X(ReadStreamGetOffset, "CcChunkReadStream::GetOffset")                                                        \
    X(ReadStreamReadChar, "CcChunkReadStream::ReadChar")                                                          \
    X(ReadStreamReadShort, "CcChunkReadStream::ReadShort")                                                        \
    X(ReadStreamReadInt, "CcChunkReadStream::ReadInt")                                                            \
    X(ReadStreamReadFloat, "CcChunkReadStream::ReadFloat")                                                        \
    X(ReadStreamReadBlock, "CcChunkReadStream::ReadBlock")                                                        \
    X(WriteHeaderAssign, "CcWriteHeaderData::operator=")                                                          \
    X(WriteStreamCtor, "CcChunkWriteStream::CcChunkWriteStream")                                                  \
    X(WriteStreamDtor, "CcChunkWriteStream::~CcChunkWriteStream")                                                 \
    X(WriteStreamAssign, "CcChunkWriteStream::operator=")                                                         \
    X(WriteStreamOpenHeader, "CcChunkWriteStream::OpenHeader")                                                    \
    X(WriteStreamCloseHeader, "CcChunkWriteStream::CloseHeader")                                                  \
    X(WriteStreamWriteChar, "CcChunkWriteStream::WriteChar")                                                      \
    X(WriteStreamWriteShort, "CcChunkWriteStream::WriteShort")                                                    \
    X(WriteStreamWriteInt, "CcChunkWriteStream::WriteInt")                                                        \
    X(WriteStreamWriteFloat, "CcChunkWriteStream::WriteFloat")                                                    \
    X(WriteStreamWriteBlock, "CcChunkWriteStream::WriteBlock")                                                    \
    X(PositionCtor, "CcPosition::CcPosition")                                                                     \
    X(PositionAssign, "CcPosition::operator=")                                                                    \
    X(PositionAssignCoord, "CcPosition::operator=(CcCoord3d&)")                                                   \
    X(PositionSetPosAndTracePortals, "CcPosition::SetPosAndTracePortals")                                         \
    X(OrientationCtor, "CcOrientation::CcOrientation")                                                            \
    X(OrientationAssign, "CcOrientation::operator=")                                                              \
    X(OrientationAssignCoord, "CcOrientation::operator=(CcCoord3d&)")                                             \
    X(OrientationAssignRot, "CcOrientation::operator=(CcMatrixRot&)")                                             \
    X(OrientationAssignPosition, "CcOrientation::operator=(CcPosition&)")                                         \
    X(OrientationAssignRoom, "CcOrientation::operator=(CcRoom*)")                                                 \
    X(PosNodeCtor, "CcPosNode::CcPosNode")                                                                        \
    X(PosNodeDtor, "CcPosNode::~CcPosNode")                                                                       \
    X(PosNodeAssign, "CcPosNode::operator=")                                                                      \
    X(PosNodeNotifyChange, "CcPosNode::NotifyChange")                                                             \
    X(PosNodeSetParent, "CcPosNode::SetParent")                                                                   \
    X(PosNodeGetWorldRelation, "CcPosNode::GetWorldRelation")                                                     \
    X(PosNodeGetNodeRelation, "CcPosNode::GetNodeRelation")                                                       \
    X(PosNodeRetNodeRelation, "CcPosNode::RetNodeRelation")                                                       \
    X(SrtCtor, "CcSrtNode::CcSrtNode")                                                                            \
    X(SrtCopyCtor, "CcSrtNode::CcSrtNode(const&)")                                                                \
    X(SrtAssign, "CcSrtNode::operator=")                                                                          \
    X(SrtDtor, "CcSrtNode::~CcSrtNode")                                                                           \
    X(SrtNotifyChange, "CcSrtNode::NotifyChange")                                                                 \
    X(SrtCalcHashValue, "CcSrtNode::CalcHashValue")                                                               \
    X(SrtGetWorldRelation, "CcSrtNode::GetWorldRelation")                                                         \
    X(SrtGetNodeRelation, "CcSrtNode::GetNodeRelation")                                                           \
    X(SrtSetParent, "CcSrtNode::SetParent")                                                                       \
    X(SrtDeleteHierarchy, "CcSrtNode::DeleteHierarchy")                                                           \
    X(SrtTraceRoomFromRoot, "CcSrtNode::TraceRoomFromRoot")                                                       \
    X(SrtSetMatrixRotation, "CcSrtNode::SetMatrixRotation")                                                       \
    X(SrtSetAxisRotation, "CcSrtNode::SetAxisRotation")                                                           \
    X(SrtSetQuatRotation, "CcSrtNode::SetQuatRotation")                                                           \
    X(SrtGetRotation, "CcSrtNode::GetRotation")                                                                   \
    X(SrtGetRoom, "CcSrtNode::GetRoom")                                                                           \
    X(SrtSetRoom, "CcSrtNode::SetRoom")                                                                           \
    X(SrtHide, "CcSrtNode::Hide")                                                                                 \
    X(SrtUnhide, "CcSrtNode::Unhide")                                                                             \
    X(SrtCreateDynamicBsp, "CcSrtNode::CreateDynamicBsp")                                                         \
    X(SrtEnableDynamicBsp, "CcSrtNode::EnableDynamicBsp")                                                         \
    X(SrtDisableDynamicBsp, "CcSrtNode::DisableDynamicBsp")                                                       \
    X(SrtCreateLoadedEntity, "CcSrtNode::CreateLoadedEntity")                                                     \
    X(SrtDuplicate, "CcSrtNode::Duplicate")                                                                       \
    X(SrtCalcBoxHalf, "CcSrtNode::CalcBox(half)")                                                                 \
    X(SrtCalcBox, "CcSrtNode::CalcBox(max, min)")                                                                 \
    X(SrtIsObject, "CcSrtNode::IsObject")                                                                         \
    X(SrtIsNull, "CcSrtNode::IsNull")                                                                             \
    X(SrtIsLight, "CcSrtNode::IsLight")                                                                           \
    X(SrtSetVampireMode, "CcSrtNode::SetVampireMode")                                                             \
    X(SrtSetObjectID, "CcSrtNode::SetObjectID")                                                                   \
    X(SrtSetAmbience, "CcSrtNode::SetAmbience")                                                                   \
    X(SrtNewParent, "CcSrtNode::NewParent")                                                                       \
    X(SrtLinkAsChildOf, "CcSrtNode::LinkAsChildOf")                                                               \
    X(SrtUnlinkFromHierarchy, "CcSrtNode::UnlinkFromHierarchy")                                                   \
    X(SrtUnlinkFromParent, "CcSrtNode::UnlinkFromParent")                                                         \
    X(SrtUnlinkFromChildren, "CcSrtNode::UnlinkFromChildren")                                                     \
    X(NamedCtor, "CcNamedSrtNode::CcNamedSrtNode")                                                                \
    X(NamedCopyCtor, "CcNamedSrtNode::CcNamedSrtNode(const&)")                                                    \
    X(NamedDtor, "CcNamedSrtNode::~CcNamedSrtNode")                                                               \
    X(NamedAssign, "CcNamedSrtNode::operator=")                                                                   \
    X(NamedGetBlueprint, "CcNamedSrtNode::GetBlueprint")                                                          \
    X(NamedGetByName, "CcNamedSrtNode::GetByName")                                                                \
    X(NamedClearNames, "CcNamedSrtNode::ClearNames")                                                              \
    X(NullCtor, "CcNull::CcNull")                                                                                 \
    X(NullCopyCtor, "CcNull::CcNull(const&)")                                                                     \
    X(NullDtor, "CcNull::~CcNull")                                                                                \
    X(NullAssign, "CcNull::operator=")                                                                            \
    X(NullResetMembers, "CcNull::ResetMembers")                                                                   \
    X(NullDetachFromRoom, "CcNull::DetachFromRoom")                                                               \
    X(NullAttachToRoom, "CcNull::AttachToRoom")                                                                   \
    X(NullSetRoom, "CcNull::SetRoom")                                                                             \
    X(NullCreateLoadedEntity, "CcNull::CreateLoadedEntity")                                                       \
    X(NullDuplicate, "CcNull::Duplicate")                                                                         \
    X(NullIsNull, "CcNull::IsNull")                                                                               \
    X(NullGetBlueprint, "CcNull::GetBlueprint")                                                                   \
    X(NullAddToRoom, "CcNull::AddToRoom")                                                                         \
    X(NullMakeBlueprint, "CcNull::MakeBlueprint")                                                                 \
    X(NullClone, "CcNull::Clone")                                                                                 \
    X(BspNodePolyCtor, "CcBspNodePoly::CcBspNodePoly")                                                            \
    X(BspNodePolyCopyCtor, "CcBspNodePoly::CcBspNodePoly(const&)")                                                \
    X(BspNodePolyDtor, "CcBspNodePoly::~CcBspNodePoly")                                                           \
    X(BspNodePolyAssign, "CcBspNodePoly::operator=")                                                              \
    X(BspNodeCtor, "CcBspNode::CcBspNode")                                                                        \
    X(BspNodeCopyCtor, "CcBspNode::CcBspNode(const&)")                                                            \
    X(BspNodeDtor, "CcBspNode::~CcBspNode")                                                                       \
    X(BspNodeAssign, "CcBspNode::operator=")                                                                      \
    X(BspTreeCtor, "CcBspTree::CcBspTree")                                                                        \
    X(BspTreeCopyCtor, "CcBspTree::CcBspTree(const&)")                                                            \
    X(BspTreeDtor, "CcBspTree::~CcBspTree")                                                                       \
    X(BspTreeAssign, "CcBspTree::operator=")                                                                      \
    X(BspPolyCtor, "CcBspPoly::CcBspPoly")                                                                        \
    X(BspPolyCtorObj, "CcBspPoly::CcBspPoly(CcObjPolygon*)")                                                      \
    X(BspPolyCtorPolygon, "CcBspPoly::CcBspPoly(CcPolygon*)")                                                     \
    X(BspPolyCopyCtor, "CcBspPoly::CcBspPoly(const&)")                                                            \
    X(BspPolyDtor, "CcBspPoly::~CcBspPoly")                                                                       \
    X(BspPolyAssign, "CcBspPoly::operator=")                                                                      \
    X(BspPolyAddToList, "CcBspPoly::AddToList")                                                                   \
    X(BspPolyAddToNode, "CcBspPoly::AddToNode")                                                                   \
    X(BspPolyGetSplitSide, "CcBspPoly::GetSplitSide")                                                             \
    X(BspPolySplit, "CcBspPoly::Split")                                                                           \
    X(BspPolyListCtor, "CcBspPolyList::CcBspPolyList")                                                            \
    X(BspPolyListCopyCtor, "CcBspPolyList::CcBspPolyList(const&)")                                                \
    X(BspPolyListDtor, "CcBspPolyList::~CcBspPolyList")                                                           \
    X(BspPolyListAssign, "CcBspPolyList::operator=")                                                              \
    X(BspPolyListCreateBspTree, "CcBspPolyList::CreateBspTree")                                                   \
    X(LoadableCtor, "CcLoadableEntity::CcLoadableEntity")                                                         \
    X(LoadableDtor, "CcLoadableEntity::~CcLoadableEntity")                                                        \
    X(LoadableAssign, "CcLoadableEntity::operator=")                                                              \
    X(LoadedEntityCtor, "CcLoadedEntity::CcLoadedEntity")                                                         \
    X(LoadedEntityDtor, "CcLoadedEntity::~CcLoadedEntity")                                                        \
    X(LoadedEntityAssign, "CcLoadedEntity::operator=")                                                            \
    X(LoadedEntityLink, "CcLoadedEntity::Link")                                                                   \
    X(LoadedMaterialCtor, "CcLoadedMaterial::CcLoadedMaterial")                                                   \
    X(LoadedMeshCtor, "CcLoadedMesh::CcLoadedMesh")                                                               \
    X(LoadedObjectCtor, "CcLoadedObject::CcLoadedObject")                                                         \
    X(LoadedRoomCtor, "CcLoadedRoom::CcLoadedRoom")                                                               \
    X(LoadedNullCtor, "CcLoadedNull::CcLoadedNull")                                                               \
    X(LoadedLightCtor, "CcLoadedLight::CcLoadedLight")                                                            \
    X(LoadedBlueprintCtor, "CcLoadedBlueprint::CcLoadedBlueprint")                                                \
    X(LoadedMaterialDtor, "CcLoadedMaterial::~CcLoadedMaterial")                                                  \
    X(LoadedMeshDtor, "CcLoadedMesh::~CcLoadedMesh")                                                              \
    X(LoadedObjectDtor, "CcLoadedObject::~CcLoadedObject")                                                        \
    X(LoadedRoomDtor, "CcLoadedRoom::~CcLoadedRoom")                                                              \
    X(LoadedNullDtor, "CcLoadedNull::~CcLoadedNull")                                                              \
    X(LoadedLightDtor, "CcLoadedLight::~CcLoadedLight")                                                           \
    X(LoadedBlueprintDtor, "CcLoadedBlueprint::~CcLoadedBlueprint")                                               \
    X(LoadedSceneCtor, "CcLoadedScene::CcLoadedScene")                                                            \
    X(LoadedSceneDtor, "CcLoadedScene::~CcLoadedScene")                                                           \
    X(LoadedSceneAssign, "CcLoadedScene::operator=")                                                              \
    X(LoadedSceneOptimizeMaterials, "CcLoadedScene::OptimizeMaterials")                                           \
    X(LoadedSceneGetSrtNodeByNamePrefix, "CcLoadedScene::GetSrtNodeByName(name, prefix)")                         \
    X(LoadedSceneGetSrtNodeByName, "CcLoadedScene::GetSrtNodeByName")                                             \
    X(LoadedSceneGetSrtNodeByReference, "CcLoadedScene::GetSrtNodeByReference")                                   \
    X(LoadedSceneGetEntityByName, "CcLoadedScene::GetEntityByName")                                               \
    X(LoadedSceneGetEntityByNamePrefix, "CcLoadedScene::GetEntityByName(e, name, prefix)")                        \
    X(LoadedSceneGetEntityByReference, "CcLoadedScene::GetEntityByReference")                                     \
    X(BlueprintCtorMesh, "CcBlueprint::CcBlueprint(CcMesh*)")                                                     \
    X(BlueprintCtorNull, "CcBlueprint::CcBlueprint(CcNull*)")                                                     \
    X(BlueprintCtorLight, "CcBlueprint::CcBlueprint(CcLight*)")                                                   \
    X(BlueprintCopyCtor, "CcBlueprint::CcBlueprint(const&)")                                                      \
    X(BlueprintAssign, "CcBlueprint::operator=")                                                                  \
    X(BlueprintDtor, "CcBlueprint::~CcBlueprint")                                                                 \
    X(BlueprintLink, "CcBlueprint::Link")                                                                         \
    X(BlueprintUnLink, "CcBlueprint::UnLink")                                                                     \
    X(BlueprintDelete, "CcBlueprint::Delete")                                                                     \
    X(BlueprintGetFirst, "CcBlueprint::GetFirst")                                                                 \
    X(BlueprintGetNext, "CcBlueprint::GetNext")                                                                   \
    X(BlueprintGetPrev, "CcBlueprint::GetPrev")                                                                   \
    X(BlueprintGetMesh, "CcBlueprint::GetMesh")                                                                   \
    X(BlueprintGetNull, "CcBlueprint::GetNull")                                                                   \
    X(BlueprintGetLight, "CcBlueprint::GetLight")                                                                 \
    X(BlueprintGetNode, "CcBlueprint::GetNode")                                                                   \
    X(BlueprintGetName, "CcBlueprint::GetName")                                                                   \
    X(BlueprintMakeInstance, "CcBlueprint::MakeInstance")                                                         \
    X(ObjectContainerCtor, "CcObjectContainer::CcObjectContainer")                                                \
    X(ObjectContainerDtor, "CcObjectContainer::~CcObjectContainer")                                               \
    X(ObjectContainerAssign, "CcObjectContainer::operator=")                                                      \
    X(LoadedMaterialAssign, "CcLoadedMaterial::operator=")                                                        \
    X(LoadedMeshAssign, "CcLoadedMesh::operator=")                                                                \
    X(LoadedObjectAssign, "CcLoadedObject::operator=")                                                            \
    X(LoadedRoomAssign, "CcLoadedRoom::operator=")                                                                \
    X(LoadedNullAssign, "CcLoadedNull::operator=")                                                                \
    X(LoadedLightAssign, "CcLoadedLight::operator=")                                                              \
    X(LoadedBlueprintAssign, "CcLoadedBlueprint::operator=")                                                      \
    X(LoadedSceneGetNextMesh, "CcLoadedScene::GetNextMesh")                                                       \
    X(LoadedSceneGetNextObject, "CcLoadedScene::GetNextObject")                                                   \
    X(LoadedSceneGetNextMaterial, "CcLoadedScene::GetNextMaterial")                                               \
    X(LoadedSceneGetNextRoom, "CcLoadedScene::GetNextRoom")                                                       \
    X(LoadedSceneGetNextNull, "CcLoadedScene::GetNextNull")                                                       \
    X(LoadedSceneGetNextLight, "CcLoadedScene::GetNextLight")                                                     \
    X(LoadedSceneGetNextBlueprint, "CcLoadedScene::GetNextBlueprint")                                             \
    X(LoadedSceneGetMeshByName, "CcLoadedScene::GetMeshByName")                                                   \
    X(LoadedSceneGetMeshByNamePrefix, "CcLoadedScene::GetMeshByName(name, prefix)")                               \
    X(LoadedSceneGetMeshByReference, "CcLoadedScene::GetMeshByReference")                                         \
    X(LoadedSceneGetObjectByName, "CcLoadedScene::GetObjectByName")                                               \
    X(LoadedSceneGetObjectByNamePrefix, "CcLoadedScene::GetObjectByName(name, prefix)")                           \
    X(LoadedSceneGetObjectByReference, "CcLoadedScene::GetObjectByReference")                                     \
    X(LoadedSceneGetMaterialByName, "CcLoadedScene::GetMaterialByName")                                           \
    X(LoadedSceneGetMaterialByNamePrefix, "CcLoadedScene::GetMaterialByName(name, prefix)")                       \
    X(LoadedSceneGetMaterialByReference, "CcLoadedScene::GetMaterialByReference")                                 \
    X(LoadedSceneGetRoomByName, "CcLoadedScene::GetRoomByName")                                                   \
    X(LoadedSceneGetRoomByNamePrefix, "CcLoadedScene::GetRoomByName(name, prefix)")                               \
    X(LoadedSceneGetRoomByReference, "CcLoadedScene::GetRoomByReference")                                         \
    X(LoadedSceneGetNullByName, "CcLoadedScene::GetNullByName")                                                   \
    X(LoadedSceneGetNullByNamePrefix, "CcLoadedScene::GetNullByName(name, prefix)")                               \
    X(LoadedSceneGetNullByReference, "CcLoadedScene::GetNullByReference")                                         \
    X(LoadedSceneGetLightByName, "CcLoadedScene::GetLightByName")                                                 \
    X(LoadedSceneGetLightByNamePrefix, "CcLoadedScene::GetLightByName(name, prefix)")                             \
    X(LoadedSceneGetLightByReference, "CcLoadedScene::GetLightByReference")                                       \
    X(LoadedSceneGetBlueprintByName, "CcLoadedScene::GetBlueprintByName")                                         \
    X(LoadedSceneGetBlueprintByNamePrefix, "CcLoadedScene::GetBlueprintByName(name, prefix)")                     \
    X(LoadedSceneGetBlueprintByReference, "CcLoadedScene::GetBlueprintByReference")                               \
    X(MappingCoordsAssign, "CcMappingCoords::operator=")                                                          \
    X(VertexCtor, "CcVertex::CcVertex")                                                                           \
    X(VertexDtor, "CcVertex::~CcVertex")                                                                          \
    X(VertexAssign, "CcVertex::operator=")                                                                        \
    X(VertexAddToMesh, "CcVertex::AddToMesh")                                                                     \
    X(PolygonCtor, "CcPolygon::CcPolygon")                                                                        \
    X(PolygonDtor, "CcPolygon::~CcPolygon")                                                                       \
    X(PolygonAssign, "CcPolygon::operator=")                                                                      \
    X(PolygonResetMembers, "CcPolygon::ResetMembers")                                                             \
    X(PolygonAddToMesh, "CcPolygon::AddToMesh")                                                                   \
    X(PolygonSetMappingCoord, "CcPolygon::SetMappingCoord")                                                       \
    X(PolygonSetMappingCoords, "CcPolygon::SetMappingCoords")                                                     \
    X(PolygonGetMappingCoords, "CcPolygon::GetMappingCoords")                                                     \
    X(MaterialCtor, "CcMaterial::CcMaterial")                                                                     \
    X(MaterialDtor, "CcMaterial::~CcMaterial")                                                                    \
    X(MaterialAssign, "CcMaterial::operator=")                                                                    \
    X(MaterialEq, "CcMaterial::operator==")                                                                       \
    X(MaterialResetMembers, "CcMaterial::ResetMembers")                                                           \
    X(MaterialDeleteMembers, "CcMaterial::DeleteMembers")                                                         \
    X(MaterialAddToWorld, "CcMaterial::AddToWorld")                                                               \
    X(MaterialAttachToWorld, "CcMaterial::AttachToWorld")                                                         \
    X(MeshCtorDefault, "CcMesh::CcMesh")                                                                          \
    X(MeshCopyCtorScene, "CcMesh::CcMesh(const&)")                                                                \
    X(MeshAssignScene, "CcMesh::operator=")                                                                       \
    X(MeshDtorScene, "CcMesh::~CcMesh")                                                                           \
    X(MeshResetMembers, "CcMesh::ResetMembers")                                                                   \
    X(MeshDestroyMembers, "CcMesh::DestroyMembers")                                                               \
    X(MeshGetBlueprint, "CcMesh::GetBlueprint")                                                                   \
    X(MeshSetVampireMode, "CcMesh::SetVampireMode")                                                               \
    X(MeshGetVampireMode, "CcMesh::GetVampireMode")                                                               \
    X(MeshInvertNormals, "CcMesh::InvertNormals")                                                                 \
    X(MeshSetPortal, "CcMesh::SetPortal")                                                                         \
    X(MeshSetBackdrop, "CcMesh::SetBackdrop")                                                                     \
    X(MeshGetType, "CcMesh::GetType")                                                                             \
    X(MeshAddVertex, "CcMesh::AddVertex")                                                                         \
    X(MeshAddPolygon, "CcMesh::AddPolygon")                                                                       \
    X(MeshSetBuildState, "CcMesh::SetBuildState")                                                                 \
    X(MeshCalcSphere, "CcMesh::CalcSphere")                                                                       \
    X(MeshRecalcVertexNormals, "CcMesh::RecalcVertexNormals")                                                     \
    X(MeshGetNbVertices, "CcMesh::GetNbVertices")                                                                 \
    X(MeshGetNbPolygons, "CcMesh::GetNbPolygons")                                                                 \
    X(MeshGetNextVertex, "CcMesh::GetNextVertex")                                                                 \
    X(MeshGetVertex, "CcMesh::GetVertex")                                                                         \
    X(MeshGetPolygon, "CcMesh::GetPolygon")                                                                       \
    X(MeshGetRadius, "CcMesh::GetRadius")                                                                         \
    X(MeshClone, "CcMesh::Clone")                                                                                 \
    X(MeshAddToWorld, "CcMesh::AddToWorld")                                                                       \
    X(MeshAttachToWorld, "CcMesh::AttachToWorld")                                                                 \
    X(SortObjectCtor, "CcSortObject::CcSortObject")                                                               \
    X(SortObjectCopyCtor, "CcSortObject::CcSortObject(const&)")                                                   \
    X(SortObjectAssign, "CcSortObject::operator=")                                                                \
    X(CustomObjectCtor, "CcCustomObject::CcCustomObject")                                                         \
    X(CustomObjectCopyCtor, "CcCustomObject::CcCustomObject(const&)")                                             \
    X(CustomObjectDtor, "CcCustomObject::~CcCustomObject")                                                        \
    X(CustomObjectAssign, "CcCustomObject::operator=")                                                            \
    X(CustomObjectAddToRoom, "CcCustomObject::AddToRoom")                                                         \
    X(CustomObjectDetachFromRoom, "CcCustomObject::DetachFromRoom")                                               \
    X(ObjectCtor, "CcObject::CcObject")                                                                           \
    X(ObjectCopyCtor, "CcObject::CcObject(const&)")                                                               \
    X(ObjectAssign, "CcObject::operator=")                                                                        \
    X(ObjectDtor, "CcObject::~CcObject")                                                                          \
    X(ObjectResetMembers, "CcObject::ResetMembers")                                                               \
    X(ObjectDetachFromMesh, "CcObject::DetachFromMesh")                                                           \
    X(ObjectDestroyMembers, "CcObject::DestroyMembers")                                                           \
    X(ObjectSetVampireMode, "CcObject::SetVampireMode")                                                           \
    X(ObjectGetVampireMode, "CcObject::GetVampireMode")                                                           \
    X(ObjectSetPortalRoom, "CcObject::SetPortalRoom")                                                             \
    X(ObjectSetPortalType, "CcObject::SetPortalType")                                                             \
    X(ObjectGetPortalType, "CcObject::GetPortalType")                                                             \
    X(ObjectGetPolygon, "CcObject::GetPolygon")                                                                   \
    X(ObjectGetVertex, "CcObject::GetVertex")                                                                     \
    X(ObjectHide, "CcObject::Hide")                                                                               \
    X(ObjectUnhide, "CcObject::Unhide")                                                                           \
    X(ObjectSetRoom, "CcObject::SetRoom")                                                                         \
    X(ObjectLink, "CcObject::Link")                                                                               \
    X(ObjectUnlink, "CcObject::Unlink")                                                                           \
    X(ObjectSetMesh, "CcObject::SetMesh")                                                                         \
    X(ObjectGetMesh, "CcObject::GetMesh")                                                                         \
    X(ObjectAttachToRoom, "CcObject::AttachToRoom")                                                               \
    X(ObjectAttachToWorld, "CcObject::AttachToWorld")                                                             \
    X(ObjectAddToRoom, "CcObject::AddToRoom")                                                                     \
    X(ObjectAddToWorld, "CcObject::AddToWorld")                                                                   \
    X(ObjectCreateLoadedEntity, "CcObject::CreateLoadedEntity")                                                   \
    X(ObjectDuplicate, "CcObject::Duplicate")                                                                     \
    X(ObjectIsObject, "CcObject::IsObject")                                                                       \
    X(ObjectSetObjectID, "CcObject::SetObjectID")                                                                 \
    X(ObjectSetAmbience, "CcObject::SetAmbience")                                                                 \
    X(ObjectCreateDynamicBsp, "CcObject::CreateDynamicBsp")                                                       \
    X(ObjectDisableDynamicBsp, "CcObject::DisableDynamicBsp")                                                     \
    X(ObjectEnableDynamicBsp, "CcObject::EnableDynamicBsp")                                                       \
    X(ObjectCalcBox, "CcObject::CalcBox")                                                                         \
    X(ObjectAddToBspList, "CcObject::AddToBspList")                                                               \
    X(ObjectGetDynamicBsp, "CcObject::GetDynamicBsp")                                                             \
    X(ObjectGetCurrentRadius, "CcObject::GetCurrentRadius")                                                       \
    X(ListVertexCtor, "CcListVertex::CcListVertex")                                                               \
    X(ListVertexDtor, "CcListVertex::~CcListVertex")                                                              \
    X(ListVertexAssign, "CcListVertex::operator=")                                                                \
    X(ListVertexUnlink, "CcListVertex::Unlink")                                                                   \
    X(ListVertexLinktoGeneral, "CcListVertex::LinktoGeneral")                                                     \
    X(ListVertexLinktoTemp, "CcListVertex::LinktoTemp")                                                           \
    X(CcRoomCtorDefault, "CcRoom::CcRoom()")                                                                        \
    X(CcRoomCtor, "CcRoom::CcRoom(CcWorld*)")                                                                       \
    X(CcRoomCopyCtor, "CcRoom::CcRoom(const&)")                                                                     \
    X(CcRoomAssign, "CcRoom::operator=")                                                                            \
    X(CcRoomDtor, "CcRoom::~CcRoom")                                                                                \
    X(CcRoomDeleteMembers, "CcRoom::DeleteMembers")                                                                 \
    X(CcRoomResetMembers, "CcRoom::ResetMembers")                                                                   \
    X(CcRoomGetStaticBsp, "CcRoom::GetStaticBsp")                                                                   \
    X(CcRoomGetPortalBsp, "CcRoom::GetPortalBsp")                                                                   \
    X(CcRoomGetNextObject, "CcRoom::GetNextObject")                                                                 \
    X(CcRoomGetNextLight, "CcRoom::GetNextLight")                                                                   \
    X(CcRoomGetNextNull, "CcRoom::GetNextNull")                                                                     \
    X(CcRoomGetNextRoom, "CcRoom::GetNextRoom")                                                                     \
    X(CcRoomGetPrevRoom, "CcRoom::GetPrevRoom")                                                                     \
    X(CcRoomGetWorld, "CcRoom::GetWorld")                                                                           \
    X(CcRoomGetRoomId, "CcRoom::GetRoomId")                                                                         \
    X(CcRoomClearPosFromPortals, "CcRoom::ClearPosFromPortals")                                                     \
    X(CcRoomTracePortals, "CcRoom::TracePortals")                                                                   \
    X(CcRoomCreateStaticBsp, "CcRoom::CreateStaticBsp")                                                             \
    X(CcRoomCreateDynamicBsp, "CcRoom::CreateDynamicBsp")                                                           \
    X(CcRoomCreatePortalBsp, "CcRoom::CreatePortalBsp")                                                             \
    X(CcRoomRemoveStaticBsp, "CcRoom::RemoveStaticBsp")                                                             \
    X(CcRoomFreeze, "CcRoom::Freeze")                                                                               \
    X(CcWorldCtor, "CcWorld::CcWorld")                                                                              \
    X(CcWorldCopyCtor, "CcWorld::CcWorld(const&)")                                                                  \
    X(CcWorldAssign, "CcWorld::operator=")                                                                          \
    X(CcWorldDtor, "CcWorld::~CcWorld")                                                                             \
    X(CcWorldCreateRoom, "CcWorld::CreateRoom")                                                                     \
    X(CcWorldGetFirstRoom, "CcWorld::GetFirstRoom")                                                                 \
    X(CcWorldGetNextMaterial, "CcWorld::GetNextMaterial")                                                           \
    X(CcWorldGetNextBlueprint, "CcWorld::GetNextBlueprint")                                                         \
    X(CcWorldGetRoomByName, "CcWorld::GetRoomByName")                                                               \
    X(CcWorldGetRoomById, "CcWorld::GetRoomById")                                                                   \
    X(CcWorldGetNextGlobalNull, "CcWorld::GetNextGlobalNull")                                                       \
    X(CcWorldGetNextGlobalObject, "CcWorld::GetNextGlobalObject")                                                   \
    X(CcWorldGetNullByName, "CcWorld::GetNullByName")                                                               \
    X(CcWorldGetObjectByName, "CcWorld::GetObjectByName")                                                           \
    X(CcWorldGetLightByName, "CcWorld::GetLightByName")                                                             \
    X(CcWorldCreateStaticBsp, "CcWorld::CreateStaticBsp")                                                           \
    X(CcWorldCreateAllStaticBsp, "CcWorld::CreateAllStaticBsp")                                                     \
    X(CcWorldCreateAllPortalBsp, "CcWorld::CreateAllPortalBsp")                                                     \
    X(CcWorldCreateAllDynamicBsp, "CcWorld::CreateAllDynamicBsp")                                                   \
    X(CcWorldRemoveAllStaticBsp, "CcWorld::RemoveAllStaticBsp")                                                     \
    X(CcWorldFreezeAll, "CcWorld::FreezeAll")                                                                       \
    X(CcWorldCreateBox, "CcWorld::CreateBox")                                                                     \
    X(ObjectListVertices, "CcObject::ListVertices")                                                               \
    X(CcRoomListVertices, "CcRoom::ListVertices")                                                                 \
    X(CcRoomClearPaint, "CcRoom::ClearPaint")                                                                     \
    X(CcWorldSmoothAll, "CcWorld::SmoothAll")                                                                     \
    X(CcWorldVertexPaint, "CcWorld::VertexPaint")                                                                 \
    X(CcRoomLoadScene, "CcRoom::LoadScene")                                                                       \
    X(CcRoomSaveScene, "CcRoom::SaveScene")                                                                       \
    X(CcPolyVertexProject, "CcPolyVertex::Project")                                                               \
    X(CcDistClipProcessPoly, "CcDistClip::ProcessPoly")                                                           \
    X(CcClippingRectSetRect, "CcClippingRect::SetRect")                                                           \
    X(CcClippingRectProcessPoly, "CcClippingRect::ProcessPoly")                                                   \
    X(CcClippingShapeFinish, "CcClippingShape::Finish")                                                           \
    X(CcClippingShapeProcessPoly, "CcClippingShape::ProcessPoly")                                                 \
    X(ObjPolygonRender, "CcObjPolygon::Render")                                                                   \
    X(ObjPolygonRenderToShape, "CcObjPolygon::RenderToShape")                                                     \
    X(ProjectorPolyClipPolygon, "CcProjectorPoly::ClipPolygon")                                                   \
    X(ProjectorPolyRender, "CcProjectorPoly::Render")                                                             \
    X(TexLayerPolyRender, "CcTexLayerPoly::Render")                                                               \
    X(RenderListDtor, "CcRenderList::~CcRenderList")                                                              \
    X(LinkSortSort, "CcLinkSort::Sort")                                                                           \
    X(ObjectAddVisiblePolygons, "CcObject::AddVisiblePolygonsToRenderList")                                       \
    X(RoomAddVisibleObjects, "CcRoom::AddVisibleObjectsToRenderList")                                             \
    X(RoomInitializeForRendering, "CcRoom::InitializeForRendering") \
    X(ProjectorCtor, "CcProjector::CcProjector")                                                                  \
    X(ProjectorDtor, "CcProjector::~CcProjector")                                                                 \
    X(ProjectorSetPartial, "CcProjector::SetPartial")                                                             \
    X(ProjectorSetDarken, "CcProjector::SetDarken")                                                               \
    X(ProjectorSetTexture, "CcProjector::SetTexture")                                                             \
    X(ProjectorSetColor, "CcProjector::SetColor")                                                                 \
    X(ProjectorAddToRoom, "CcProjector::AddToRoom")                                                               \
    X(ProjectorAttachToRoom, "CcProjector::AttachToRoom")                                                         \
    X(ProjectorSetRoom, "CcProjector::SetRoom")                                                                   \
    X(ProjectorGetCameraRelation, "CcProjector::GetCameraRelation")                                               \
    X(ProjectorPaintProjection, "CcProjector::PaintProjection")                                                   \
    X(ProjectorPaintObject, "CcProjector::PaintObject")                                                           \
    X(LensFlareCtor, "CcLensFlare::CcLensFlare")                                                                  \
    X(LensFlareDtor, "CcLensFlare::~CcLensFlare")                                                                 \
    X(LensFlareCreate, "CcLensFlare::Create") \
    X(LightCtor, "CcLight::CcLight")                                                                               \
    X(LightCopyCtor, "CcLight::CcLight(const&)")                                                                   \
    X(LightDtor, "CcLight::~CcLight")                                                                              \
    X(LightAssign, "CcLight::operator=")                                                                           \
    X(LightResetMembers, "CcLight::ResetMembers")                                                                  \
    X(LightDetachFromRoom, "CcLight::DetachFromRoom")                                                              \
    X(LightAttachToRoom, "CcLight::AttachToRoom")                                                                  \
    X(LightSetLightMap, "CcLight::SetLightMap")                                                                    \
    X(LightSetRoom, "CcLight::SetRoom")                                                                            \
    X(LightHide, "CcLight::Hide")                                                                                  \
    X(LightUnhide, "CcLight::Unhide")                                                                              \
    X(LightIsLight, "CcLight::IsLight")                                                                            \
    X(LightGetBlueprint, "CcLight::GetBlueprint")                                                                  \
    X(LightMakeBlueprint, "CcLight::MakeBlueprint")                                                                \
    X(LightCreateLoadedEntity, "CcLight::CreateLoadedEntity")                                                      \
    X(LightAddToRoom, "CcLight::AddToRoom")                                                                        \
    X(LightDuplicate, "CcLight::Duplicate")                                                                        \
    X(LightClone, "CcLight::Clone")                                                                                \
    X(LightGetCameraRelation, "CcLight::GetCameraRelation")                                                        \
    X(LightPaintRoom, "CcLight::PaintRoom")                                                                        \
    X(LightPaintObject, "CcLight::PaintObject") \
    X(SpriteTemplateCtor, "CcSpriteTemplate::CcSpriteTemplate")                                                    \
    X(SpriteTemplateDtor, "CcSpriteTemplate::~CcSpriteTemplate")                                                   \
    X(SpriteCtor, "CcSprite::CcSprite")                                                                            \
    X(SpriteCopyCtor, "CcSprite::CcSprite(const&)")                                                                \
    X(SpriteDtor, "CcSprite::~CcSprite")                                                                           \
    X(SpriteAssign, "CcSprite::operator=")                                                                         \
    X(SpriteResetMembers, "CcSprite::ResetMembers")                                                                \
    X(SpriteDestroyMembers, "CcSprite::DestroyMembers")                                                            \
    X(SpriteDetachFromRoom, "CcSprite::DetachFromRoom")                                                            \
    X(SpriteGetRoom, "CcSprite::GetRoom")                                                                          \
    X(SpriteSetRoom, "CcSprite::SetRoom")                                                                          \
    X(SpriteSetTemplate, "CcSprite::SetTemplate")                                                                  \
    X(SpriteSetSize, "CcSprite::SetSize")                                                                          \
    X(SpriteAddToRoom, "CcSprite::AddToRoom")                                                                      \
    X(SpriteAttachToRoom, "CcSprite::AttachToRoom")                                                                \
    X(SpritePostSort, "CcSprite::PostSort")                                                                        \
    X(TempSpriteCtor, "CcTempSprite::CcTempSprite")                                                                \
    X(TempSpriteCopyCtor, "CcTempSprite::CcTempSprite(const&)")                                                    \
    X(TempSpriteDtor, "CcTempSprite::~CcTempSprite")                                                               \
    X(TempSpriteAssign, "CcTempSprite::operator=")                                                                 \
    X(RoomAddVisibleSprites, "CcRoom::AddVisibleSpritesToRenderList") \
    X(LensEffectDtor, "CcLensEffect::~CcLensEffect")                                                               \
    X(LensEffectRenderFlare, "CcLensEffect::RenderLensFlare")                                                      \
    X(LensEffectRenderStar, "CcLensEffect::RenderLensStar")                                                        \
    X(RoomAddVisibleLights, "CcRoom::AddVisibleLights")                                                            \
    X(CameraCtor, "CcCamera::CcCamera")                                                                            \
    X(CameraDtor, "CcCamera::~CcCamera")                                                                           \
    X(CameraSetPosAndTrace, "CcCamera::SetPosAndTracePortals")                                                     \
    X(CameraRenderLine, "CcCamera::RenderLine")                                                                    \
    X(CameraCreateTempSprite, "CcCamera::CreateTempSprite")                                                        \
    X(CameraCreateTempSpriteSpline, "CcCamera::CreateTempSprite(spline)")                                          \
    X(CameraRenderLayerPolys, "CcCamera::RenderLayerPolys")                                                        \
    X(CameraRenderRoom, "CcCamera::RenderRoom")                                                                    \
    X(CameraRenderMirror, "CcCamera::RenderRoom (a mirror)")                                                        \
    X(CameraRender, "CcCamera::Render")                                                                            \
    X(GtConvert, "GtConvert")                                                                                      \
    X(GtImageResize, "GtImage::Resize")                                                                            \
    X(GtImageLoadAs, "GtImage::LoadAs")                                                                            \
    X(GtTgaLoad, "GtTga::Load")                                                                                    \
    X(GtTextureLoadTexture, "GtTextureGroup::LoadTexture")                                                         \
    X(GtTextureRefDelete, "GtTextureReference::~GtTextureReference")                                               \
    X(GtFontRead, "GtFont::Read")                                                                                  \
    X(GtFontPrint, "GtFont::Print")                                                                                \
    X(GtFontPutChar, "GtFont::PutChar")                                                                            \
    X(GtDeviceStretch, "GtDevice::BlitStretch (the quad)")                                                         \
    X(GtDeviceStretchRotate, "GtDevice::BlitStretchRotate (the turned quad)")                                      \
    X(GtDeviceFill, "GtDevice::Fill (the quad)")                                                                   \
    X(GtDeviceClipPoly, "GtDevice::ClipPoly")                                                                      \
    X(GtDeviceProcessPoly, "GtDevice::ProcessPoly")                                                                \
    X(GtDeviceSetClipWindow, "GtDevice::SetClipWindow")                                                            \
    X(GtOpenDevice, "GtOpenDevice")                                                                                \
    X(GtEnumDevices, "GtEnumDevices")

namespace pux::cc::probe {

enum Id {
#define CC_PROBE_ID(id, name) id,
    CC_PROBE_LIST(CC_PROBE_ID)
#undef CC_PROBE_ID
        Count
};

// [function][precision control: 0 = 24-bit, 1 = reserved, 2 = 53-bit, 3 = 64-bit]
extern unsigned g_calls[Count][4];

// Distinct full control words seen (rounding, exception masks too), with counts.
struct ControlWord {
    unsigned short cw;
    unsigned count;
};
extern ControlWord g_words[8];

inline void hit(Id id) {
    unsigned short cw;
#ifdef CC_PORTABLE
    cw = 0x007f;  // no x87: counted as the reference precision
#else
    __asm__ volatile("fnstcw %0" : "=m"(cw));
#endif
    ++g_calls[id][(cw >> 8) & 3];
    for (ControlWord& w : g_words) {
        if (w.count && w.cw != cw) continue;
        w.cw = cw;
        ++w.count;
        break;
    }
}

void write_log();  // at DLL_PROCESS_DETACH

}  // namespace pux::cc::probe

#define CC_PROBE(id) ::pux::cc::probe::hit(::pux::cc::probe::id)
