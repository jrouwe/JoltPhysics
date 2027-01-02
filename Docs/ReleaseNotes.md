# Release Notes

For breaking API changes see [this document](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/APIChanges.md).

## Unreleased changes

### New functionality

* The Samples application now runs in a web browser using WebGPU. See [Build/README.md](../Build/README.md) for build instructions.
* Added a WebGPU implementation of `ComputeSystem` (`CreateComputeSystemWGPU`, enabled through the `JPH_USE_WGPU` CMake option when compiling with emscripten). Needs the Vulkan SDK to work. The application needs to be linked with `-sJSPI` or `-sASYNCIFY` because the `ComputeQueue` interface is blocking.
* Added the `JPH_USE_WASM_THREADS` CMake option to compile the WASM build with multithreading support.
* Added support for PowerPC VSX, the SIMD extension for PowerPC. It is used automatically on 64-bit PowerPC Little Endian.
* `GaussianElimination` now uses Gaussian elimination with partial pivoting and back substitution instead of Gauss-Jordan elimination with full pivoting.
* Added `ContactListener::OnContactSolved` which reports the impulses that the velocity solver applied to a contact (per point normal impulses, friction impulses and angular friction impulse). It is opt-in per contact through `ContactSettings::mReportContactSolved` and is also called for contacts resolved by continuous collision detection.
* Installing Jolt now also installs `JoltConfigVersion.cmake`, so that `find_package` can be used with a version, e.g. `find_package(Jolt 5.8)`. Any installed version with the same major version that is equal to or newer than the requested version is accepted. Use a range to be more strict, e.g. `find_package(Jolt 5.8...<5.9)`.

### Bug fixes

* Floating point exceptions are now disabled while executing compute shaders on the CPU. GPUs don't raise FP exceptions and MSVC can vectorize the emulated shader code using SIMD lanes with uninitialized data, causing spurious FP exceptions (e.g. an overflow in `HairGridNormalize`).
* `JobSystemThreadPool` could run out of jobs ("No jobs available!" assert) when its worker threads didn't get scheduled, e.g. when there were more worker threads than CPU cores available to the process. The assert is a trace now and the underlying issue has been fixed.
* `ConvexHullShape::GetTrianglesNext` would not split faces into multiple batches when the number of triangles in a single face was bigger than `inMaxTrianglesRequested`. In this case it would return 0 which made the calling code think that all triangles were collected when they were not.
* `DVec3::ToVec3RoundUp/Down` could round in the wrong direction on SSE4.1, AVX and NEON when the CPU was set to flush denormals to zero. `FPFlushDenormals` now also sets the denormals-are-zero flag on x86 so that it treats denormal inputs the same as on ARM.
* `HeightFieldShape::GetTrianglesNext` could return the same triangles multiple times when the output buffer was full in the middle of a block.
* A body that rotated 1.0e-6 radians or less per step kept its angular velocity but never rotated, e.g. at 600 Hz every angular velocity below 6e-4 rad/s was lost. Lowered the cut off to 1.0e-15 radians.
* `HeightFieldShape::Clone` of a height field without any collision returned a shape that had uninitialized buffers and could report collision.
* `HeightFieldShapeSettings::CalculateBitsPerSampleForError` read out of bounds when `mSampleCount` was not a multiple of `mBlockSize`.
* A flat `HeightFieldShape` with a number of blocks per side that is not a power of 2 could return collisions and triangles beyond its far edges (and read out of bounds) because the inside-out height range of the padding blocks became valid after dequantization.
* On MinGW, `SharedMutex::try_lock` / `try_lock_shared` could trigger a libstdc++ assert (`__ret == 0`) in debug builds when multiple threads used a mutex for the first time simultaneously. The mutex is now initialized in its constructor. See [bug report](https://sourceforge.net/p/mingw-w64/bugs/1044/).
* `MotionProperties::SetMassProperties` replaced small but valid inertia tensors (all principal moments below about 1e-6 kg m^2) with the inertia of a sphere of radius 1 m. The degenerate inertia check is now relative to the mass of the body.
* `EmptyShape` did not save its center of mass in `SaveBinaryState`, so it was lost when restoring the shape.
* `TriangleShape` with a convex radius counted the convex radius twice in `ESupportMode::IncludeConvexRadius` and `ESupportMode::Default` mode, and ignored it in `ESupportMode::ExcludeConvexRadius` mode. This e.g. caused triangle vs plane collisions to report collisions too early with too large a penetration depth. The convex radius is now also scaled.
* `RotatedTranslatedShape::CollideSoftBodyVertices` did not transform the scale before passing it to the inner shape, resulting in incorrect soft body collision when the shape was rotated and non-uniformly scaled.
* `CapsuleShape::GetSupportingFace` returned the side of the cylinder for every direction when the cylinder was shorter than `cCapsuleProjectionSlop` (2 cm). When such a capsule was resting on one of its ends, its contact points could be up to its radius away from its deepest point, so it could sink into the floor. The supporting face of a capsule now goes through the support points of the two spheres (like `TaperedCapsuleShape`) instead of lying on the side of the cylinder.
* `ManifoldBetweenTwoFaces` and `ClipPolyVsEdge` could produce contact points far away (or off the polygon edge) when a 2-vertex supporting edge was parallel or nearly parallel to the penetration axis, or when projecting clipped points onto a plane nearly perpendicular to the penetration axis (such as an upright short capsule on a large box). Both paths now guard against near-degenerate angles/edges and fall back to the single contact point.
* `Vec3::ReinterpretAsInt`, `Vec4::ReinterpretAsInt` and `UVec4::ReinterpretAsFloat` violated the strict aliasing rule on platforms that don't use SSE or NEON (e.g. PowerPC, LoongArch and RISC-V). When compiled with GCC 16 and link time optimizations this caused the simulation to produce incorrect results (the `PhysicsDeterminismTests` failed and could hang on PowerPC 64-bit Little Endian).
* `TaperedCapsuleShape::GetVolume` returned the volume of the bounding box of the shape. It now returns the exact volume.
* Created workaround for GCC 16 bug that caused corrupted values for `Vec3::sUnitSphere` and `GetTrianglesContextVertexList::sCreateUnitSphereHelper`, see #2258.
* `ScaledShape::GetInnerRadius` returned a negative radius for mirrored shapes. This could cause bodies with `EMotionQuality::LinearCast` to tunnel through other bodies.
* `CapsuleShape`, `TaperedCapsuleShape` and `TaperedCylinderShape` lost their density and user data settings when the shapes reduced to a simpler shape (e.g. `CapsuleShape` to `SphereShape` because the height is zero).
* Fixed a tangent ray reporting two hits on a sphere when collecting back faces.
* `VehicleConstraint` used the shape origin instead of the center of mass to compute the suspension stiffness for springs using `FrequencyAndDamping` / `MassNormalizedStiffnessAndDamping`. Vehicles whose center of mass is offset along another axis than the up axis will behave differently.
* `LinearCurve::GetValue` could return a value slightly outside of the range of the curve because of floating point round off. A tire friction curve with a minimum value of 0 could produce a slightly negative number resulting in a NaN friction (by default friction is combined with `Sqrt(friction1 * friction2)`).
* `Ellipse::GetClosestPoint` never returned for a point very far away (e.g. a swing very far outside the limits in `SwingTwistConstraint` or `SixDOFConstraint`), which caused `PhysicsSystem::Update` to hang.
* `Ellipse::GetClosestPoint` (used by the swing limits of `SwingTwistConstraint` and `SixDOFConstraint`) could trigger a spurious invalid floating point operation exception when compiled with MSVC in Release with `CROSS_PLATFORM_DETERMINISTIC` and `DOUBLE_PRECISION` and floating point exceptions enabled.
* `ESwingType::Pyramid` swing limits in `SwingTwistConstraint` and `SixDOFConstraint` used a single constraint for both swing axes. A body that was pushed into a corner of the pyramid would jitter instead of coming to rest and could end up far outside its limits.
* `SixDOFConstraint::GetConstraintSettings` discarded the spring settings for the translation limits, turning soft limits into hard limits when recreating the constraint.
* The forces applied by an anti rollbar in a `VehicleConstraint` were wrong. The effect depended on the time step and was way too strong. The bug has been fixed, but vehicles with anti rollbars need to be retuned: Multiply the old `VehicleAntiRollBar::mStiffness` by `dt * (c + dt * k)` to keep the behavior the same, where `dt` is the time step and `k` and `c` are the stiffness and damping of the suspension spring. When you're configuring the suspension using frequency / damping, you can get these values by placing a breakpoint in `VehicleConstraint::SetupVelocityConstraint` and inspecting the `damping` and `stiffness` variables before they are divided by `cos_angle`. The default value of `VehicleAntiRollBar::mStiffness` has been increased from 1000 to 55000 so that the samples behave the same as before. This value is tuned for a 1500 kg car and can make light vehicles unstable, so scale it with the mass of your vehicle. Note that vehicles that were saved with the old default will still load a stiffness of 1000 and need to be updated.
* In double precision mode, `NarrowPhaseQuery::CastRay`, `NarrowPhaseQuery::CastShape`, `BroadPhaseQuery::CastAABox`, `BroadPhaseQuery::CollideSphere` and `BroadPhaseQuery::CollideOrientedBox` could miss a body at large world coordinates due to rounding in the broad phase. Bodies using `EMotionQuality::LinearCast` could tunnel through other bodies for the same reason. `BroadPhaseQuery::CastRay` now takes a `const RRayCast &`. `BroadPhaseQuery::CollideSphere` and `BroadPhaseQuery::CollidePoint` now take an `RVec3Arg` position.
* `EPAPenetrationDepth` could use uninitialized barycentric coordinates when the closest triangle was a sliver. This resulted in random contact points and made the simulation non-deterministic in rare cases.
* `CharacterVirtual` still applied its weight to the ground body when the contact listener set `CharacterContactSettings::mCanReceiveImpulses` to false.
* `CharacterVirtual` could crash or get a NaN velocity when it collided with a soft body or with a body that had some of its degrees of freedom disabled.
* `PulleyConstraint` did not work correctly when one or more of the bodies were static or kinematic.
* `VehicleConstraint` activated a dynamic body that had been removed from the `PhysicsSystem` (but not destroyed) when a wheel was touching it and the wheel collision test was not done every step (see `VehicleConstraint::SetNumStepsBetweenCollisionTestActive`). This caused a crash.
* `VehicleConstraintSettings::RestoreBinaryState` crashed because the wheels were not created before restoring them. The type of the wheels is now stored in the stream.
* `BodyCreationSettings::mUserData` and `ConstraintSettings::mUserData` were not saved by `SaveBinaryState`.
* `PathConstraintPath::SetIsLooping` was not serialized in an `ObjectStream`, so a looping path was no longer looping after loading it.
* `Body::GetSoftBodyCreationSettings` did not set `SoftBodyCreationSettings::mMakeRotationIdentity` to false, so recreating a soft body that had a rotation baked that rotation into the vertices.
* `MotorcycleController::SaveState` did not save the integrated lean angle. This caused the simulation to diverge after restoring state when `MotorcycleControllerSettings::mLeanSpringIntegrationCoefficient` was not 0.
* `DistanceConstraint` used the positions of the bodies from before the last correction to calculate its position error. Errors were corrected one solver iteration (or simulation step) too late.
* `SixDOFConstraint` calculated the wrong velocity correction when all translation axis were fixed at an offset from the constraint position (`mLimitMin` = `mLimitMax` != 0).
* `SixDOFConstraint::SetTranslationLimits` and `SetRotationLimits` did not enable friction when changing an axis from fixed to not fixed.
* `GearConstraint` and `RackAndPinionConstraint` crashed when one of the bodies was static and changed the velocity of kinematic bodies.
* `HingeConstraint` position motors took the shortest path to the target angle, even when the limits blocked that path. In this case the motor would push against the limit forever.
* `PathConstraintPathHermite::GetPointOnPath` returned a point that was not on the path for negative fractions.
* `ConvexHullShape::CastRay` against a flat convex hull (2 faces) tested against a wrong edge, causing incorrect hits and misses.
* `TriangleShape` with a convex radius and a negative scale returned bounds that were too small or invalid. `TriangleShape::GetTrianglesNext` did not flip the winding order when the shape was scaled inside out.
* `PlaneShape` returned a supporting face that was too small when colliding with a convex shape that was scaled up, causing missing contact points.
* `MutableCompoundShape` queries continued after the collector requested an early out. This caused extra hits and made `GetIntersectingSubShapes` write beyond the end of the supplied buffer.
* `StaticCompoundShape::CollidePoint` didn't call the `ShapeFilter` for the compound itself.
* An empty `MutableCompoundShape` required 32 sub shape ID bits, so adding it to another compound failed.
* `Shape::ScaleShape` only returned an error when all components of the scale were zero instead of when any of them was.
* `HeightFieldShape::GetHeights` returned the offset instead of `cNoCollisionValue` for a height field without any collision.
* `CollideShapeVsShapePerLeaf` ignored `CollideShapeSettings::mMaxSeparationDistance` when finding overlapping leaves, didn't fill in `CollideShapeResult::mBodyID2` and continued after an early out.
* `InternalEdgeRemovingCollector` continued to report hits after an early out and `NarrowPhaseQuery::CollideShapeWithInternalEdgeRemoval` missed bodies when used with `ClosestHitPerBodyCollisionCollector`.
* `TransformedShape::GetSubShapeTransformedShape` returned the wrong sub shape when the transformed shape was itself a sub shape of another shape.
* `TransformedShape::CollectTransformedShapes` did not set `ShapeFilter::mBodyID2`.
* `PhysicsSystem::OptimizeBroadPhase`, `PhysicsSystem::Update`, `BodyInterface::AddBodiesPrepare` and `BodyInterface::AddBodiesAbort` could write beyond the end of a stack when the broad phase tree was very deep. This could happen when the distances between bodies varied by many orders of magnitude.
* `PhysicsSystem::OptimizeBroadPhase` could free nodes that were in use by a broad phase query on another thread.
* A broad phase query that started while `PhysicsSystem::Update` or `PhysicsSystem::OptimizeBroadPhase` was swapping the broad phase tree could lock the wrong mutex, so nodes that were being visited could be freed by another thread.
* `Indexify` did not weld all vertices that were within the weld distance. This could lead to less efficient `MeshShape`s.
* `GJKClosestPoint::CastShape` restarted with a wrong search direction after advancing along the ray.
* `StaticCompoundShapeSettings::Create` lost the user data when the compound had a single sub shape that was not at the origin.
* When a `CharacterContactListener` rejected a contact with another `CharacterVirtual`, the character could move through all other `CharacterVirtual` objects during that step.
* `Hair` added density to the grid for vertices that don't exist when not all strands had the same number of vertices.
* Repeatedly adding and removing a batch of bodies in a broad phase layer that was empty during every `PhysicsSystem::Update` leaked nodes until the 'Out of nodes' error triggered.
* `SwingTwistConstraint` position motors drove in the wrong direction when only the swing or only the twist motor was a position motor and the axis without motor was rotated away from the target orientation. It now ignores the rotation around that axis, like `SixDOFConstraint`.
* When `PhysicsSettings::mNumPositionSteps` was 0, bodies in a large island (128 or more contacts and constraints) did not get their bounding box updated, their force and torque were not reset and they never went to sleep.
* A soft body hitting a kinematic body would not properly see its velocity.
* A soft body hitting a body with restricted angular DOFs would apply the wrong impulses on it.
* A soft body that was a line segment would fail to calculate the inertia and assert.
* Sensors did not take the vertex radius of soft bodies into account.
* Soft body kinematic rods would apply damping to the velocity.
* Soft body sleep test compared a squared velocity with a non squared velocity.
* A soft body volume constraint would not resolve itself when it was moved inside out.
* SoftBodyMotionProperties::SaveState forgot to save some of its skinning state.
* SoftBodySharedSettings::CreateConstraints could accidentally add the same edge twice.
* When two fast moving bodies with `EMotionQuality::LinearCast` collided, the impulse was applied to the second body as if it was still at the start of the time step, which gave it the wrong angular velocity.
* Fixed determinism on MSVC ARM64 - it emitted FMA instructions in /fp:precise mode.
* Fixed Release builds with MSVC for ARM64: `Vec3`/`Vec4` multiplied by a float, the `Vec3` constructors and `Sqrt` could use 0 instead of the Z or W component of another vector due to a compiler bug, and `Vec3`, `Vec4` and `Quat::IsNaN` always returned false when compiling with `/fp:fast`.
* Fixed `Array::erase` moving and destroying non-trivially copyable elements when erasing an empty range.

## v5.7.0

### New functionality

* The Samples application now runs on iOS and Android. See [Build/README.md](../Build/README.md) for more information about the controls.
* Added support for 64-bit `ObjectLayer`. This e.g. allows for more groups in case you're using `ObjectLayerPairFilterMask`.
* Added `ModifyShapes` overload to `MutableCompoundShape`. Adds the ability to change position, rotation and shape at the same time.
* `EstimateCollisionResponse` now takes surface velocities into account.
* When `ENABLE_INSTALL` is on (the default), CMake now appends `d` to the Debug library name (e.g. `libJoltd.a`) so you can install Debug and Release libraries side by side.

### Bug fixes

#### Compiler

* MSVC Build Tools 14.52 in combination with `/fp:fast` introduced some extra optimizations that were incompatible with Jolt. This caused failures in `Quat` multiplications and `FlipSign`. This completely broke the simulation.
* MinGW32 defines `__STDCPP_DEFAULT_NEW_ALIGNMENT__` as 16 but its allocations are actually 8 byte aligned. This caused unaligned read access violations in `TriangleSplitterBinning::mBins`.

#### Simulation

* Avoiding overflow to INF if inverse effective mass is denormal. When restricting the rotation of an object using `EAllowedDOFs`, a tiny rotation in a restricted axis can cause the effective mass of the angular friction component to overflow to INF and cause a FP exception.
* Clamping warm start impulse ratio to avoid the simulation from exploding when updating the physics system with wildly different delta times. Note that this is not a perfect solution, so it is still recommended to step physics at a fixed time step.
* Fix out of bounds read for a body activated during the continous collision detection step.
* `VehicleEngineSettings::mInertia` and `mAngularDamping` were not serialized in an `ObjectStream` or from `SaveBinaryState`/`RestoreBinaryState`.
* Fixed an issue where a body with motion quality `LinearCast` could pass through another body if its center of mass was offset.
* Fixed an issue where `GearConstraint` would apply the wrong torque to body 2.
* `CharacterVirtual::WalkStairs` and `CharacterVirtual::StickToFloor` could trigger an assert when stepping onto another virtual character.

#### Collision Detection

* If `GJKClosestPoint::CastShape` failed to converge, it was accidentally using the rejected support point to calculate the contact point. In some cases this could lead to returning the wrong contact point.
* When colliding with very long and thin triangles, GJK could fail to find the closest point to the triangle because it used a fixed epsilon to determine if the triangle was too thin. Changed this epsilon so that it is dependent on the length of the edges of the triangle so that we fall back to closest point to edge in those cases.
* Handling of convex/sphere collision/cast checks against degenerate triangles. A `MeshShape` attached to a `Body` with a certain transform could result in an almost degenerate triangle becoming degenerate. The code now handles this.
* `HeightFieldShape::SetHeights` corrupted the bounding volume tree when the number of blocks was not a power of 2. This resulted in collision queries possibly failing to report the correct collision.
* Fixed `HeightFieldShape::SetHeights` not updating the last range block of a level with an odd number of blocks. This resulted in collision queries possibly failing to report the correct collision.
* `ConvexHullShape::GetSupportingFace` could return a face that did not contain the deepest vertex, resulting in objects being able to penetrate more than they should.

#### Hair

* Fixed jitter in hair simulation on macOS/iOS. The shader compiler shuffled two instructions that it shouldn't have.
* `ComputeSystemVK` now falls back to non-cached host memory on GPUs that don't have memory that is both host coherent and host cached (e.g. Mali).
* `ComputeSystemVK` no longer requires the `VK_EXT_debug_utils` instance extension to be present.

#### Multi Threading

* Changed the queue in `JobSystemThreadPool` so that a worker thread that doesn't wake up cannot prevent new jobs from being added to the queue.
* Fixed macOS thread performance checker warnings. Note that this requires suppressing 1 warning on the application side. See [Build/README.md](../Build/README.md).
* `Semaphore::Acquire` ignored `sem_wait`'s `EINTR`. `JobSystemWithBarrier` could finish a wait early on Linux.
* Fixed a race condition in `JobSystemWithBarrier` where a job that was added to a barrier could finish before the barrier counted it. When this happened, `WaitForJobs` could return too early resulting in memory corruption and a hang.
* Suppressing clang thread safety analysis warnings which appeared under XCode 27.

### Removed functionality

* Removed `PhysicsSettings::mDeterministicSimulation`. Turning this off has negative impact on stacking. The simulation is now always deterministic.
* Removed support for using `std::vector` instead of `JPH::Array` (define `JPH_USE_STD_VECTOR`). This is a pretty obscure build option and not worth the continous testing needed to support it.

## v5.6.0

### New functionality

* Added interface to run compute shaders on the GPU with implementations for DX12, Vulkan and Metal. These interfaces can be disabled by setting `JPH_USE_DX12`, `JPH_USE_VK`, `JPH_USE_MTL` and `JPH_USE_CPU_COMPUTE` to `OFF`. To build on macOS, you'll need to have dxc and spirv-cross installed. The easiest way to install them is by installing the Vulkan SDK.
* Added a strand based hair simulation running on GPU
	* System is based on Cosserad rods.
	* Can use long range attachment constraints to limit the stretch of hairs.
	* Supports simulation (guide) and render (follow) hairs.
	* Hair vs hair collision is handled by accumulating the average velocity in a grid and using those velocities to drive hairs.
	* Supports collision with the environment, although it only supports ConvexHull and CompoundShapes at the moment.
	* The roots of the hairs can be skinned to the scalp mesh.
	* Note that this is still work in progress, some things that still need to be done are listed in Hair.h.
* Implemented a new friction model. This friction model is cheaper to execute (15 % faster, 40% less memory for Pyramid test) and doesn't favor the first contact manifold point. Instead of applying friction at every contact point, we now calculate the average contact point and apply friction there. Friction consists of 2 linear constraints and 1 angular constraint. The linear constraints use the `friction_coefficient * sum(contact_impulse)` to determine the max linear friction impulse, the angular constraint uses `friction_coefficient * sum(distance_friction_point_to_contact_point * contact_impulse)` to determine the max angular friction impulse.
* Increased maximum value of `HeightFieldShape::mBitsPerSample` to 16 to be able to create height fields that more closely match the uncompressed height values.
* Made tolerance that's used in the internal edge removal algorithm configurable in `CollideShapeSettings::mInternalEdgeRemovalVertexToleranceSq` and `PhysicsSettings::mInternalEdgeRemovalVertexToleranceSq`.
* Added support for RISC-V RVV, the SIMD extension for RISC-V.
* Added `JPH_BUILD_SHARED_LIBS` cmake variable to determine whether to build static or shared libraries (it defaults to `BUILD_SHARED_LIBS`). This allows embedding Jolt as a static library within a shared library.
* Simulation stats: Added tracking of collision steps. This way we can know by how many steps we need to divide the numbers to get averages per step.
* Added support for glTF `KHR_physics_rigid_bodies` constraint motors. This adds `ESpringMode::MassNormalizedStiffnessAndDamping` to be able to specify the spring parameters mass-normalized / in acceleration-mode. It also adds `EMotorState::PositionAndVelocity` which creates a force proportional to `stiffness * (position_target - position_current) + damping * (velocity_target - velocity_current)`.
* Added `Ragdoll::DriveToPoseUsingMotors` variant that drives to a pose using both position and velocity.
* Added `Body::ApplyBodyCreationSettings` and `Body::ApplySoftBodyCreationSettings` to be able to update a body with creation settings after creation.
* Added `ShapeCastSettings::mExtraConvexRadius` which inflates the query shape by an extra convex radius.
* Up to 40% performance improvement (scene dependent) and up to 70% memory reduction (scene dependent).

### Bug Fixes

* Made it possible to make a class outside the `JPH` namespace serializable.
* `VehicleConstraint`s are automatically disabled when the vehicle body is not in the `PhysicsSystem`.
* Fixed an issue where a character could get stuck. If the character was teleported inside an area surrounded by slopes that are steeper than `mMaxSlopeAngle`, the code to stop the constraint solver from ping ponging between two planes didn't work properly.
* Fixed an issue where collide/cast shape against a triangle that was scaled inside out would return a hit result with `mShape2Face` in incorrect winding order. This caused an incorrect normal in the enhanced internal edge removal algorithm. This in turn resulted in objects not settling properly on dense triangle grids.
* When using `Body::AddForce` to apply gravity, bodies could gain extra energy during elastic collisions. We now cancel added forces in the direction of the contact normal if the body starts in collision to negate this energy gain.
* Made `MoveKinematic` more accurate when rotating a body by a very small angle.
* Kinematic bodies were assigned to the same island as bodies that were constrained to / in contact with them. This led to larger simulation islands and impacted performance.
* Fixed contact callbacks for body with motion quality `LinearCast` vs a soft body. Previously, the contacts would be reported accidentally through the regular `ContactListener`. Now they're properly reported through the `SoftBodyContactListener`.
* Fixed `CharacterVirtual::GetFirstContactForSweep` crashing if the body that it hit was removed from another thread between `CastShape` and `GetTransformedShape`.
* Fixed `CharacterVirtual` speeding up beyond requested speed when sliding along a wall that was low enough to trigger stair walking yet high enough to not step up completely.
* Fixed `CharacterVirtual` sometimes not fully taking character padding into account when moving through the environment.
* Fixed an issue that broke cross platform determinism between ARM64 and x64 builds when compiling with double precision.
* Fixed some warnings when compiling with clang using C++26.
* Fixed unit test failures + floating point exceptions in Samples when using MSVC 18.6.0.

### Deprecated

* Support for Universal Windows Platform (not properly supported on VS2026 anymore).
* Support for Windows ARM32 (not properly supported on VS2026 anymore).
* Support for compilers older than Visual Studio 2022, Clang 16 or GCC 12.

## v5.5.0

### New functionality

* Added new define `JPH_TRACK_SIMULATION_STATS` which tracks simulation statistics on a per body basis. This can be used to figure out bodies are the most expensive to simulate.
* Added `RagdollSettings::CalculateConstraintPriorities` which calculates constraint priorities that boost the priority of joints towards the root of the ragdoll.
* `BoxShape`, `CylinderShape` and `TaperedCylinderShape` will now automatically reduce the convex radius if the specified value is too big for the shape (instead of erroring out).
* Added ability to configure the thickness of triangles when colliding with soft bodies through `CollideSoftBodyVerticesVsTriangles::sTriangleThickness`.
* Added `JPH_DEFAULT_ALLOCATE_ALIGNMENT` which allows defining the default `Allocate` alignment if your allocator's alignment is different from the alignment as defined by `__STDCPP_DEFAULT_NEW_ALIGNMENT__`.

### Bug Fixes

* Visual Studio 2026 support.
* A 6DOF constraint that constrains all rotation axis in combination with a body that has some of its rotation axis locked would not constrain the rotation in the unlocked axis.
* Added include `type_traits` for `std::is_trivial` to avoid compile error on macOS with clang 21.
* Fixed compilation error when using Jolt in conjunction with the `_CRTDBG_MAP_ALLOC` define on Windows.
* Fixed cast shape possibly not returning a hit when a shape cast starts touching (but not intersecting) another shape and requesting the deepest hit.
* Fixed division by zero when doing a really long (6 KM) sphere cast against a triangle. In this case the floating point accuracy became low enough so that the distance between the sphere center and the triangle (which should be 'radius') became zero instead.
* Fixed memory leak when providing invalid parameters to `TaperedCylinderShapeSettings` and creating the shape.
* Fixed collision between soft body and `TriangleShape`/`MeshShape`/`HeightFieldShape`. This would not find the closest collision point in case the shape was scaled. It would also make the triangles much thicker than intended causing collisions with back facing triangles that were very far away.

## v5.4.0

### New functionality

* Added Cosserat rods to soft bodies. This is a stick constraint with an orientation that can be used to attach geometry. Can be used e.g. to simulate vegetation in a cheap way. See the new `SoftBodyCosseratRodConstraintTest` demo.
* Added ability to drive hinge constraints with `Ragdoll::DriveToPoseUsingMotors`. This also adds `HingeConstraint::SetTargetOrientationBS` which sets the target angle in body space.
* Added `JPH_USE_EXTERNAL_PROFILE` cmake option that allows overriding the behavior of the profile macros.
* Added `SoftBodyCreationSettings::mFacesDoubleSided` which treats the faces of the soft body as double sided. This can be used to make e.g. flags double sided.
* Added functions to get the `CharacterSettings` from a `Character` and `CharacterVirtualSettings` from a `CharacterVirtual`.
* Added support for compound shapes as character shape in `CharacterVirtual`.
* Added `BodyInterface::SetIsSensor`/`IsSensor` functions.

### Bug Fixes

* Fixed bug in `ManifoldBetweenTwoFaces` which would not find the correct manifold in case face 1 had 3 or more vertices and face 2 only 2. E.g. for a box resting the long edge of a cylinder this would mean that only a single contact point was found instead of 2 (the other way around would work fine).
* Fixed bug in `ConvexHullShape::CollideSoftBodyVertices` where the wrong edge could be reported as the closest edge.
* Fixed bug in `PhysicsSystem::OptimizeBroadPhase`. When calling this function after removing all bodies from the `PhysicsSystem`, the internal nodes would not be freed until bodies are added again. This could lead to running out of internal nodes in rare cases.
* Fixed bug in `MeshShape` active edge calculation which could mark edges of non-manifold meshes as inactive instead of active.
* Fixed passing underestimate of penetration depth in `ContactListener::OnContactPersisted` when the contact comes from the contact cache.
* `QuadTree` will now fall back to the heap when running out of stack space during collision queries. Previously this would trigger an assert and some collisions would not be detected.
* Fixed `BodyInterface::MoveKinematic`, `SetLinearVelocity`, `SetAngularVelocity`, `SetLinearAndAngularVelocity`, `AddLinearVelocity`, `AddLinearAndAngularVelocity`, `SetPositionRotationAndVelocity` and `SetMotionType` when body not added to the physics system yet.
* Fixed UBSAN false positive error that detected a dirty trick in `SimShapeFilter`.
* `WheelSettingsTV` and `WheelSettingsWV` were not serializing their base class members.
* The remap tables in `SoftBodySharedSettings::OptimizationResults` mapped from new to old index instead of from old to new as was documented. The maps now behave as documented.
* Fixed an issue where soft body bend constraints could be created with identical vertices. This led to an assert triggering.
* Fixed infinite recursion when colliding a `TriangleShape` vs a `TriangleShape`.
* 32-bit MinGW g++ doesn't call the correct overload for the new operator when a type is 16 bytes aligned. This could cause unaligned read access violations.
* Fixed compiling in double precision and fixed issues with floating point contraction that caused unit test failures on LoongArch architecture.
* Added an epsilon to the `CastRay` / `CastShape` early out condition to avoid dividing by a very small number and overflowing to INF. This can cause a float overflow exception.
* Fixed Samples requiring Vulkan extension `VK_EXT_device_address_binding_report` without checking if it is available.
* Fixed Vulkan warning in Samples: VkSemaphore is being signaled by VkQueue but it may still be in use by VkSwapchainKHR.
* Fixed incorrect RTTI definition of `MotorcycleControllerSettings` which led to the members of `WheeledVehicleControllerSettings` not being serialized.
* Implemented missing `VehicleConstraint::GetConstraintSettings` function.
* Fixed colliding a compound shape vs a regular shape ignoring `CollideShapeSettings::mMaxSeparationDistance`. This potentially led to missed collisions.

## v5.3.0

### New functionality

#### Samples

* The Samples and JoltViewer can run on Linux using Vulkan. Make sure to install the Vulkan SDK before compiling (see: `Build/ubuntu24_install_vulkan_sdk.sh`).
* The Samples and JoltViewer can run on macOS using Metal.

#### MeshShape

* `MeshShape`s of up to 110M triangles are possible now, but the actual maximum is very dependent on how the triangles in the mesh are connected.
* Optimized creation of `MeshShape`. Improves build speed by about 25% and reduces number of allocations by a factor of 1000. Allocations caused contention when building meshes from multiple threads.
* Added `MeshShapeSettings::mBuildQuality` which allows selecting between faster mesh creation or faster run time performance.

#### Character

* Added `OnContactPersisted`, `OnContactRemoved`, `OnCharacterContactPersisted` and `OnCharacterContactRemoved` functions on `CharacterContactListener` to better match the interface of `ContactListener`.
* Every `CharacterVirtual` now has a `CharacterID`. This ID can be used to identify the character after removal and is used to make the simulation deterministic in case a character collides with multiple other virtual characters.
* Added support for `CharacterVirtual` to override the inner rigid body ID. This can be used to make the simulation deterministic in e.g. client/server setups.

#### Collision Detection

* Added `PhysicsSystem::SetSimShapeFilter`. This allows filtering out collisions between sub shapes within a body and can for example be used to have a single body that contains a low detail simulation shape an a high detail collision query shape. An example of a body that's both a sensor and a rigid body can be found in `ContactListenerTest`.
* Added `PhysicsSystem::SetSimCollideBodyVsBody`. This allows overriding the collision detection between two bodies. It can be used to only store the 1st hit for sensor collisions. This makes sensors cheaper if you only need to know if there is an overlap or not. An example can be found in `SimCollideBodyVsBodyTest`.
* Added `ClosestHitPerBodyCollisionCollector` which will report the closest / deepest hit per body that the collision query collides with.
* Added overridable `CollisionCollector::OnBodyEnd` that is called after all hits for a body have been processed when collecting hits through `NarrowPhaseQuery`.

#### New Platforms

* Added support for RISC-V, LoongArch and PowerPC (Little Endian) CPUs.
* Added support for WASM64.

#### Various

* Removed the use of `std::unordered_map` and `std::unordered_set` and replaced them with our own implementation: `UnorderedMap` and `UnorderedSet`.
* Added `MotionProperties::ScaleToMass`. This lets you easily change the mass and inertia tensor of a body after creation.
* Split up `Body::ApplyBuoyancyImpulse` into `Body::GetSubmergedVolume` and `Body::ApplyBuoyancyImpulse`. This allows you to use the calculated submerged volume for other purposes.
* Added binary serialization to `SkeletalAnimation`.
* Added the ability to add a sub shape at a specified index in a `MutableCompoundShape` rather than at the end.
* Added `STLLocalAllocator` which is an allocator that can be used in e.g. the `Array` class. It keeps a fixed size buffer for N elements and only when it runs out of space falls back to the heap.
* Added the following constants on PhysicsSystem: `cMaxBodiesLimit`, `cMaxBodyPairsLimit` and `cMaxContactConstraintsLimit`. These constants are the max allowable values for `PhysicsSystem::Init`. Exceeding these will trigger an assert and the system will clamp the values. Note that on a 32 bit system, you'll run out of memory before you reach these values.

### Bug fixes

* Fixed bodies gaining more energy than intended due to restitution. E.g. A restitution of 1 could lead to bodies bouncing ever higher.
* `BodyInterface::AddForce` applied a force per soft body vertex rather than to the whole body, this resulted in a soft body accelerating much more compared to a rigid body of the same mass.
* `std::push_heap`/`pop_heap` behave differently on macOS vs Windows/Linux when elements compare equal, this made the cross platform deterministic build not deterministic in some cases.
* Removing a sub shape from a `MutableCompoundShape` would not update the bounding box if the last shape was removed, which can result in a small performance loss.
* An empty `MutableCompoundShape` now returns the same local bounding box as `EmptyShape` (a point at (0, 0, 0)). This prevents floating point overflow exceptions.
* VehicleConstraint would override `Body::SetAllowSleeping` every frame, making it impossible for client code to configure a vehicle that cannot go to sleep.
* Fixed `CharacterVirtual::Contact::mIsSensorB` not being persisted in `SaveState`.
* Fixed `CharacterVirtual::Contact::mHadContact` not being true for collisions with sensors. They will still be marked as `mWasDiscarded` to prevent any further interaction.
* Fixed `Character::SetShape` failing to switch when standing inside a sensor / `Character::PostSimulation` finding a sensor as ground collision.
* Fixed numerical inaccuracy in penetration depth calculation when `CollideShapeSettings::mMaxSeparationDistance` was set to a really high value (e.g. 1000).
* Bugfix in `Semaphore::Acquire` for non-windows platform. The count was updated before waiting, meaning that the counter would become -(number of waiting threads) and the semaphore would not wake up until at least the same amount of releases was done. In practice this meant that the main thread had to do the last (number of threads) jobs, slowing down the simulation a bit.
* Fixed a bug in `ManifoldBetweenTwoFaces` that led to incorrect `ContactManifold::mRelativeContactPointsOn2` when the contact normal and the face normal were not roughly parallel. Also it possibly led to jitter in the simulation in that case.
* Fixed `InternalEdgeRemovingCollector` not working when colliding with a very dense triangle grid because it ran out of internal space. Now falling back to memory allocations when this happens to avoid ghost collisions.
* Fixed running out of stack space when simulating a really high number of active rigid bodies.
* Moved the 'broad phase bit' to the highest bit in `BodyID` to avoid running out of `NodeID`s in `BroadPhaseQuadTree` when calling `PhysicsSystem::OptimizeBroadPhase` on a tree with a very high body count.
* `TempAllocatorImpl` uses 64 bit integers internally to allow for a higher max contact constraint count.
* When inserting lots of bodies without using batching, a broad phase tree of depth > 128 can be created. If the `PhysicsSystem` was destructed in this situation, a stack overflow would cause a crash.
* When calling `PhysicsSystem::Update` with a delta time of 0, contact remove callbacks were triggered by accident for all existing contacts.
* Fixed `HingeConstraint` not having limits if `LimitsMin` was set to `-JPH_PI` or `LimitsMax` was set to `JPH_PI`. It should only be turned off if both are.
* Fixed `CylinderShape::GetSupportingFace` returning the wrong face. When the height of a cylinder was small compared to its radius, it would sink more into the ground than needed during simulation.
* When there were no active bodies, the step listeners weren't called. This meant they couldn't wake up bodies. The step listeners are now only skipped if the physics system is updated with zero delta time.
* Fixed a race condition in soft body simulation that could break determinism.
* Added overloads for placement new in the `JPH_OVERRIDE_NEW_DELETE` macro, this means it is no longer needed to do `:: new (address) JPH::class_name(constructor_arguments)` but you can do `new (address) JPH::class_name(constructor_arguments)`.
* Fixed a GCC warning `-Wshadow=global`.

## v5.2.0

### New functionality

* Added PlaneShape. An infinite plane. Negative half space is considered solid.
* Added TaperedCylinderShape. A cylinder with different top and bottom radii.
* Added EmptyShape. A shape that collides with nothing and that can be used as a placeholder or for dummy bodies.
* Use MeshShapeSettings::mPerTriangleUserData at about 25% memory increase to get per triangle user data through MeshShape::GetTriangleUserData
* Added `Shape::GetLeafShape` to be able to get a leaf shape given a sub shape ID
* Added `HeightFieldShape::GetSubShapeCoordinates` to get the triangle coordinates of a particular sub shape ID
* Split back face mode between convex/triangles for ray casts. This allows you to e.g. have meshes that do give back face hits while convex shapes don't.
* SoftBodyManifold now returns sensor contacts separately. Before this change, there was a limit of a single colliding body per soft body vertex. If the closest body happened to be a sensor this effectively disabled the collision with the world and caused artifacts. We can now also detect multiple sensor contacts per soft body and they are returned through a new interface `SoftBodyManifold::GetSensorContactBodyID`.
* Added support for running Jolt with ThreadSanitizer.
* Added support for using ScaledShape inside CharacterVirtual.
* Added ability to save/restore a simulation in parts using `StateRecorder::SetIsLastPart`. Also added `StateRecorderFilter::ShouldRestoreContact` to allow selective restoring of contacts.
* Added `JPH_DEBUG_SYMBOL_FORMAT` cmake option. This allows switching from the default dwarf symbol format to e.g. the source-map format for emscripten, which speeds up compilation.

### Bug fixes

* Fixed an issue where enhanced internal edge removal would throw away valid contacts when a dynamic compound shape is colliding with another mesh / box shape.
* Fixed an issue where the bounding volume of a HeightFieldShape was not properly adjusted when calling SetHeights leading to missed collisions.
* Workaround for CMake error `CMake Error: No output files for WriteBuild!` when using the 'Ninja Multi-Config' generator.
* When a height field was created where SampleCount / BlockSize is not a power of 2 and a soft body touched the right or bottom border of the height field, the application would crash.
* Fixed a link error `ld: error: undefined symbol: pthread_create` on FreeBSD.
* Fixed missing files ConfigurationString.h and SoftBodyUpdateContext.h when running `cmake --install`.
* Fixed various missing header files when running `cmake --install` when `ENABLE_OBJECT_STREAM=OFF`.
* When using `cmake --install` to install a shared library on Windows, the dll is installed in the 'bin' folder now.
* Fixed cmake warning: `Policy CMP0177 is not set: install() DESTINATION paths are normalized.`
* Fixed `unresolved symbol '__emutls_v._ZN3JPH11PhysicsLock6sLocksE'` when compiling Jolt as a shared library with MinGW.
* Added workaround for issue where Firefox has problems with the `_mm_blendv_ps` intrinsic when compiling to WASM.

## v5.1.0

### New functionality

#### Soft Body

* Added support for applying a global force to a soft body through Body::AddForce.
* Implemented better algorithm to split soft body constraints into parallel groups. This makes the soft body simulation 10-20% faster and also enables multithreading LRA, bend, volume and skinned constraints.
* Added approximate ACos function which speeds up dihedral bend constraints by approx. 10%.
* Improved sorting of LRA soft body constraints to improve convergence.
* Added ability to draw soft body constraint evaluation order.

#### HeightField Shape

* Sped up deserialization of HeightFieldShape/MeshShape classes by optimizing reading a vector of data in StreamIn, by switching std::vector out for a custom Array class and by combining a number of allocations into one.
* Added HeightFieldShape::GetMinHeightValue/GetMaxHeightValue that can be used to know which range of heights are accepted by SetHeights.
* Allowing negative stride when getting/setting height field shape heights or materials. This improves performance if your data happens to be layed out the wrong way around.
* Added HeightFieldShapeSettings::mMaterialsCapacity which can enlarge the internal materials array capacity to avoid resizing when HeightFieldShape::SetMaterials is called with materials that weren't in use by the height field yet.
* Added Clone function to HeightFieldShape. This allows creating a copy before modifying the shape.

#### Character

* Added CharacterBaseSettings::mEnhancedInternalEdgeRemoval (default false) that allows smoother movement for both the Character and CharacterVirtual class.
* Added ability for a CharacterVirtual to collide with another CharacterVirtual by using the new CharacterVsCharacterCollision interface.
* Added the option to add an inner rigid body to a CharacterVirtual. This allows it to interact with sensors through the regular ContactListener and to be found by normal collision checks.

#### Vehicles

* Added ability to override the gravity vector per vehicle. This allows creating vehicles that can e.g. stick to the surface of a track and drive upside down. See VehicleConstraint::OverrideGravity.

#### Various

* Replaced std::vector with a custom Array class. std::vector initializes memory to zero which causes an undesired performance overhead.
* Added macro JPH_OBJECT_STREAM that controls if ObjectStream and serialized attributes are compiled into the library or not. This can reduce the size of the library if you're not using this feature.
* Added option to get a callback when a JobSystemThreadPool thread starts/stops. This allows you to e.g. set application specific thread locals.
* Added cmake option USE_ASSERTS to turn on asserts in builds other than the Debug build.
* Switch from using _DEBUG to NDEBUG to detect debug mode. NDEBUG is defined in the standard while _DEBUG is Visual Studio specific.
* The OVERRIDE_CXX_FLAGS cmake flag will now also work for MSVC and allow you to specify your own CMAKE_CXX_FLAGS_DEBUG/CMAKE_CXX_FLAGS_RELEASE flags
* BodyInterface::AddForce/Torque functions now take an optional EActivation parameter that makes it optional to activate the body. This can be used e.g. to not let the body wake up if you're applying custom gravity to a body.
* Activating bodies now resets the sleep timer when the body is already active. This prevents the body from going to sleep in the next frame and can avoid quick 1 frame naps.
* Added Clone function to MutableCompoundShape. This allows creating a copy before modifying the shape.
* QuadTree / FixedSizeFreeList: Reorder variable layout to reduce false sharing & thread syncs to reduce simulation time by approximately 5%.
* Generate a CMake config file when the project is installed. Allows for other projects to import Jolt using the find_package() functionality.
* Added USE_WASM_SIMD cmake option. This will enable SIMD on the emscripten WASM build.
* Emscripten WASM build can now be compiled cross platform deterministic and deliver the same results as Windows, Linux etc.
* Added Shape::MakeScaleValid function. This function will take a scale vector and check it against the scaling rules for the shape. If it is not valid, it will return a scale that is close to the provided scale which is valid.
* Added cmake options to toggle exception-handling and RTTI. CPP_EXCEPTIONS_ENABLED enables exceptions, CPP_RTTI_ENABLED enables RTTI. By default they're both off as Jolt doesn't use these features. In the PerformanceTest this speeds up the simulation by about 5% for MSVC, no difference was measured for clang.

### Bug fixes

* Fix for new warning in MSVC 17.10 in immintrin.h: '__check_isa_support': unreferenced inline function has been removed.
* Fix error in gcc 14. Using always_inline in debug mode causes error: "inlining failed in call to 'always_inline' 'XXX': function not considered for inlining"
* Fixed clang-18 warning "LLVMgold.so: error loading plugin ... cannot open shared object file: No such file or directory", due to https://github.com/llvm/llvm-project/issues/84271 it currently doesn't support LTO.
* Suppress GCC warning: 'XXX' may be used uninitialized in this function [-Werror=maybe-uninitialized].
* Fixed compile errors when compiling with GCC for the ARM platform.
* When calling CharacterVirtual::SetShape, a collision with a sensor would cause the function to abort as if the character was in collision.
* CharacterVirtual stick to floor / stair walk did not trigger a contact added callback on the CharacterContactListener.
* Fixed bug where the the skinned position of a soft body would update in the first sub-iteration, causing a large velocity spike and jittery behavior.
* Fixed bug where the velocity of soft body vertices would increase indefinitely when resting on the back stop of a skinned constraint.
* Fixed bug when SkinVertices for a soft body is not called every frame, the previous position of the skin was still used causing a replay of the motion of the previous frame.
* Fixed bug in cast ray vs soft body which caused missed collisions in case a back facing triangle was hit.
* Fixed handling of mass override from SoftBodyContactListener. Previously if the inverse mass of both of the soft body and the colliding body were set to 0, the soft body would still react.
* Fixed crash in Ragdoll::DriveToPoseUsingMotors when using constraints other than SwingTwistConstraint.
* Fixed -Wunused-parameter warning on GCC when building in Release mode with -Wextra.
* Fixed tolerance in assert in GetPenetrationDepthStepEPA.
* Due to a difference between the used instructions in NEON and SSE -Vec3::sZero() returned different binary results on ARM vs x86. When JPH_CROSS_PLATFORM_DETERMINISTIC is defined, we ensure that the calculation is the same now.
* Forgot to free a temporary allocation on an early out in HeightFieldShape::SetMaterials.
* Fix SSE not being enabled on x86 32-bits.
* Fixed a bug in the enhanced internal edge removal that could cause rigid bodies and characters to be affected by internal edges.
* Fixed a bug in MutableCompoundShape::AdjustCenterOfMass which would fail to update the bounding box of the shape.
* The 32 bit and 64 bit versions of the library now produce the same binary stream when serializing data to a StreamOut. Before some values would be stored as size_t which is platform dependent.

## v5.0.0

### New Functionality

#### Soft Body

* Added soft body skinning constraints. This can be used to limit the movement of soft body vertices based on a skinned mesh. See [documentation](https://jrouwe.github.io/JoltPhysics/index.html#skinning-soft-bodies) for more info or watch this [movie](https://www.youtube.com/watch?v=NXw8yMczHJg).
* Added ability to turn on/off skinning constraints and to update the max distance for all constraints with a distance multiplier.
* Added dihedral bend constraints for soft bodies. See [movie](https://www.youtube.com/watch?v=A1iswelnGH4).
* Added long range attachment constraints (also called tethers) for soft bodies.
* Added SoftBodyContactListener which allows you to get callbacks for collisions between soft bodies and rigid bodies. See [movie](https://www.youtube.com/watch?v=DmS_8d2bdOw).
* Added support for a vertex radius for soft bodies. This keeps the vertices a fixed distance away from the surface which can be used to avoid z-fighting while rendering the soft body.
* Added SoftBodySharedSettings::CreateConstraints function that can automatically generate constraints based on the faces of the soft body.
* Added ability to update a soft body outside of the physics simulation step using SoftBodyMotionProperties::CustomUpdate. This is e.g. useful if the soft body is teleported and needs to 'settle'.

#### Vehicles

* Added support for less than 1 collision test per simulation step for vehicle wheels. This behavior can be configured differently when the vehicle is active / inactive. This can be used for LODding vehicles.
* Added wheel index to VehicleConstraint::CombineFunction friction callback and calculating longitudinal and lateral friction in the same call so you can have more differentiation between wheels.
* Added ability to override the max tire impulse calculations for wheeled vehicles. See WheeledVehicleController::SetTireMaxImpulseCallback.
* Added ability to disable the lean steering limit for the motorcycle, turning this off makes the motorcycle more unstable, but gives you more control over the final steering angle.

#### Character

* CharacterVirtual will now receive an OnContactAdded callback when it collides with a sensor (but will have no further interaction).
* Added user data to CharacterVirtual.

#### Constraints

* Swing limits do not need to be symmetrical anymore for SixDOFConstraints. This requires using the new pyramid shaped swing limits (ESwingType::Pyramid). SwingTwistConstraints still requires symmetrical limits but can use the pyramid swing limits too. These are cheaper to evaluate but are less smooth.
* Twist limits no longer need to be centered around zero for SixDOFConstraints and SwingTwistConstraints, any value between -PI and PI is supported now.
* Changed the meaning of Constraint::mNumVelocity/PositionStepsOverride. Before the number of steps would be the maximum of all constraints and the default value, now an overridden value of 0 means that the constraint uses the default value, otherwise it will use the value as specified. This means that if all constraints in an island have a lower value than the default, we will now use the lower value instead of the default. This allows simulating an island at a lower precision than the default.
* Bodies can now also override the default number of solver iterations. This value is used when the body collides with another body and a contact constraint is created (for constraints, the constraint override is always used).
* Added fraction hint to PathConstraintPath::GetClosestPoint. This can be used to speed up the search along the curve and to disambiguate fractions in case a path reaches the same point multiple times (i.e. a figure-8).
* Added Constraint::ResetWarmStart and Ragdoll::ResetWarmStart. Used to notify the system that the configuration of the bodies and/or constraint has changed enough so that the warm start impulses should not be applied the next frame. You can use this function for example when repositioning a ragdoll through Ragdoll::SetPose in such a way that the orientation of the bodies completely changes so that the previous frame impulses are no longer a good approximation of what the impulses will be in the next frame.
* Multithreading the SetupVelocityConstraints job. This was causing a bottleneck in the case that there are a lot of constraints but very few possible collisions.

#### Collision Detection

* Created an object layer filter implementation that is similar to Bullet's group & mask filtering, see ObjectLayerPairFilterMask.
* Created implementations of BroadPhaseLayerInterface, ObjectVsBroadPhaseLayerFilter and ObjectLayerPairFilter that use a bit table internally. These make it easier to define ObjectLayers and with which object layers they collide.
* Renamed SensorDetectsStatic to CollideKinematicVsNonDynamic and made it work for non-sensors. This means that kinematic bodies can now get collision callbacks when they collide with other static / kinematic objects.
* Added function to query the bounding box of all bodies in the physics system, see PhysicsSystem::GetBounds.

#### Simulation

* Implemented enhanced internal edge removal algorithm. This should help reduce ghost collisions. See BodyCreationSettings::mEnhancedInternalEdgeRemoval and [movie](https://www.youtube.com/watch?v=Wh5MIiiPVDE).
* Added BodyInterface::SetUseManifoldReduction which will clear the contact cache and ensure that you get consistent contact callbacks in case the body that you're changing already has contacts.

#### Various

* Ability to enable gyroscopic forces on bodies to create the [Dzhanibekov effect](https://en.wikipedia.org/wiki/Tennis_racket_theorem).
* Supporting SIMD for WASM build. Use -msimd128 -msse4.2 options with emscripten to enable this.
* Allowing WASM build to use a custom memory allocator.
* Added DebugRendererSimple which can be used to simplify the creation of your own DebugRenderer implementation. It only requires a DrawLine, DrawTriangle and DrawText3D function to be implemented (which can be left empty).
* Added ability to update the height field materials after creation.

### Removed functionality
* Ability to restrict rotational degrees of freedom in local space, instead this is now done in world space.

### Bug fixes

* Fixed a bug in cast sphere vs triangle that could return a false positive hit against a degenerate triangle.
* Fixed bug in soft body vs tapered capsule. The calculations were slightly off causing a normal on the top or bottom sphere to be returned while the tapered part was actually closest.
* Fixed bug where colliding a cyclinder against a large triangle could return an incorrect contact point.
* Fixed bug where soft bodies would collide with sensors as if they were normal bodies.
* Sensors will no longer use speculative contacts, so will no longer report contacts before an actual contact is detected.
* Hinge limit constraint forces were clamped wrongly when the hinge was exactly at the minimum limit, making it harder to push the hinge towards the maximum limit.
* Fixed bug when a body with limited DOFs collides with static. If the resulting contact had an infinite effective mass, we would divide by zero and crash.
* Fixed unit tests failing when compiling for 32-bit Linux. The compiler defaults to using x87 instructions in this case which does not work well with the collision detection pipeline. Now defaulting to the SSE instructions.
* Fixed assert and improved interaction between a fast moving rigid body of quality LinearCast and a soft body.
* When creating a MeshShape with triangles that have near identical positions it was possible that the degenerate check decided that a triangle was not degenerate while the triangle in fact would be degenerate after vertex quantization. The simulation would crash when colliding with this triangle.
* A scaled compound shape with a center of mass of non zero would not apply the correct transform to its sub shapes when colliding with a soft body
* A soft body without any edges would hang the solver
* Fixed GCC 11.4 warning in JobSystemThreadPool.cpp: output may be truncated copying 15 bytes from a string of length 63
* Longitudinal friction impulse for wheeled/tracked vehicles could become much higher than the calculated max because each iteration it was clamped to the max friction impulse which meant the total friction impulse could be PhysicsSettings::mNumVelocitySteps times too high.
* Properly initializing current engine RPM to min RPM for wheeled/tracked vehicles. When min RPM was lower than the default min RPM the engine would not start at min RPM.
* Fixed a possible division by zero in Body::GetBodyCreationSettings when the inverse inertia diagonal had 0's.
* When specifying a -1 for min/max distance of a distance constraint and the calculated distance is incompatible with the other limit, we'll clamp it to that value now instead of ending up with min > max.
* Fixed bug that contact cache was partially uninitialized when colliding two objects with inv mass override of 0. When the contact listener would report a non zero inv mass override the next simulation step this would mean that the simulation would read garbage and potentially crash due to NaNs.

## v4.0.2

### New functionality
* Support for compiling with ninja on Windows.

### Bug fixes
* Fixed bug in Indexify function that caused it to be really slow when passing 10K identical vertices. Also fixed a problem that could have led to some vertices not being welded.
* Fixed bug in SixDOFConstraint::RestoreState that would cause motors to not properly turn on.
* Fixed a determinism issue in CharacterVirtual. The order of the contacts returned by GetActiveContacts() was not deterministic.
* Fixed issue in sample application that mouse is very sensitive when viewing with Parsec.

## v4.0.1

### New functionality
* Ability to stop overriding CMAKE_CXX_FLAGS_DEBUG/CMAKE_CXX_FLAGS_RELEASE which is important for Android as it uses a lot of extra flags. Set the OVERRIDE_CXX_FLAGS=NO cmake flag to enable this.
* Reduced size of a contact constraint which saves a bit of memory during simulation.
* Can now build a linux shared library using GCC.

### Bug fixes
* Fixed mass scaling (as provided by the ContactListener) not applied correctly to CCD objects & during solve position constraints. This led to kinematic objects being pushed by dynamic objects.
* Workaround for MSVC 17.8, limits.h doesn't include corecrt.h and triggers an error that \_\_STDC_WANT_SECURE_LIB\_\_ is not defined.
* Fixed bug in MustIncludeC logic in GetClosestPointOnTriangle.
* Removed the need for specifying -Wno-comment when compiling with GCC.

## v4.0.0

### New functionality
* Added support for soft bodies (feature still in development, see [announcement](https://x.com/jrouwe/status/1687051655898955776?s=20)).
* Support for limiting the degrees of freedom of a body to support 2D simulations (see [announcement](https://x.com/jrouwe/status/1676311800797622279?s=20)).
* Support for setting surface velocity of a body (see [announcement](https://x.com/jrouwe/status/1662727355553443844?s=20)).
* Added ability to update a height field after creation (see [announcement](https://x.com/jrouwe/status/1713670512801390829?s=20)).
* Support for non-power of 2 height fields.
* Expose a function to compare the JOLT_VERSION_ID with the version the library was compiled with to detect mismatches between library and client code.
* Added ability to specify extra ragdoll constraints that are not parent/child related.
* Ability to selectively save the state of a physics system to support replicating state over the network.
* Added constraint priority to control the order of evaluation of constraints (and thereby the most influential constraints).
* Sensors can now detect static objects.
* Ability to override mass and inertia of bodies from the ContactListener.
* Ability to specify stiffness/damping for springs instead of frequency/damping.
* Added option to disable the lean spring controller for motorcycles.
* Added vehicle callbacks at the beginning of the step listener and after wheel checks.
* Ability to override the position where the suspension and tire forces are applied.
* Support for building Jolt as a shared library on Windows.
* Optimized Indexify function from O(N^2) to O(N log(N)).

### Removed functionality
* Removed support for integration sub steps for PhysicsSystem::Update.

### New supported platforms
* 32-bit versions of Android on ARM and x86.

### Bug fixes
* Motor frequency/stiffness of 0 should turn the motor off.
* RotatedTranslatedShape::GetPosition returned the wrong value.
* If a body is removed between the broad phase detecting an overlap and the narrow phase locking the body, callbacks could be called on a body that has already been removed.
* Fixed flipped normals in EPA penetration depth algorithm which could cause the normal to point in the wrong direction for collision tests.
* Respecting the IsSensor flag for CCD bodies.
* Fixed double locking issue that could cause a deadlock while updating the AABB of a body during simulation.
* Fixed a crash when fetching a body using an invalid BodyID.
* Windows 32 vs 64-bit versions produce the same deterministic results now.
* Heightfield vs convex was not filled in in collision dispatch table. This caused sensors to assert and not detect collisions with heightfields.
* The friction applied during continuous collision detection could be sqrt(2) times too large.
* The friction was clamped independently on both tangential axis which meant that the total friction could be larger than the amount of friction that should have been allowed. It also meant that an object would slow down quicker on one axis than on another causing a curved trajectory.
* When an object wasn't moving fast enough to trigger restitution for a speculative contact, the contact was enforced at the current position rather than at the distance of the speculative contact.
* Fixed CharacterVirtual jittering issue when moving down on elevator.
* CharacterVirtual was speeding up beyond the requested speed when sliding along a wall.
* CharacterVirtual reported to be on ground for one more frame after jumping against a wall.
* Added missing delta time term in CharacterVirtual::DetermineConstraints.
* CastShape had incorrect early out condition which could cause it to miss the deepest penetration.
* Pitch/roll limit constraint for vehicles didn't work when local vehicle up did not match world up.
* Wheel contact point did not return deepest point in certain cases.
* Fix for engine RPM being much higher than wheel RPM when measured at clutch. Before we were ignoring bake and wheel torques in engine RPM calculation.
* Don't allow the vehicle to sleep when the transmission is switching.
* Fixed bug that caused suspension to be weaker when driving a vehicle over dynamic bodies.

## v3.0.0

* Support for double precision simulation for large worlds (see [announcement](https://twitter.com/jrouwe/status/1599366630273712128))
* Performance optimization that allows solving large islands on multiple threads (see [announcement](https://twitter.com/jrouwe/status/1633229953775828994))
* Vehicles now support suspensions that are at an angle with the vehicle body (instead of 90 degrees)
* Supporting cylinder based wheels for vehicles
* Experimental motor cycle physics (see [announcement](https://twitter.com/jrouwe/status/1642479907383959553))
* CharacterVirtual can now move relative to a moving object (e.g. a space ship)
* Added 2D physics example
* Added functionality to estimate the collision impulse in the contact added callback
* Added a JobSystemWithBarrier class that makes it easier to integrate with your own job system
* Support for 32-bit object layers to allow easier integration with existing collision filtering systems

## v2.0.1

* Adds ARM 32-bit support to support vcpkg-tool

## v2.0.0

### Major new functionality
* Simulation is now deterministic between Windows, Linux and macOS.
* Support for custom memory allocators.
* A new character class that lives outside the main simulation update and is mainly used for player movement (CharacterVirtual).
* Implemented skeleton mapper that can convert an animated skeleton to a ragdoll skeleton and back.
* Rack and pinion, gear and pulley constraints have been added.
* Ability for sensors to detect collisions with sleeping bodies.
* Improved engine model for wheeled vehicles.
* Most constraints can now also be configured in local space.

### New supported compilers
* MinGW
* GCC

### New supported platforms
* All intel platforms supporting SSE2 and higher (was SSE4.2)
* 32-bit applications (was 64 bit only)
* Windows on ARM
* Windows UWP
* macOS
* iOS
* WebAssembly

## v1.1.0

* Optimizations.

## v1.0.0

* Initial stable release.
