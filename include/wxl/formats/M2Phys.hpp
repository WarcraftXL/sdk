// SPDX-License-Identifier: GPL-3.0-or-later
// The physics file (.phys, also a chunked model's PFDC chunk, the same bytes inline): the chunk table by file version
// and the records of a rig's bodies, shapes and joints as stored.

#pragma once

#include "wxl/formats/M2Format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

/// What a physics file holds, as stored. Tags are the reversed order of Chunks.hpp (Tag("BDY4")); chunks follow one
/// another from the start of the file, the first being PHYS. A PFDC chunk's data ends with padding: fewer than 8
/// bytes, or a chunk header of zeros, ends the chunks. Nothing here says what a reader does with a record.
namespace wxl::formats::m2::phys
{
    /// The shape kinds (Shape::type) and the joint kinds (Joint::type); `index` selects the record in that kind's array.
    enum class ShapeType : int16_t
    {
        Box = 0,
        Capsule = 1,
        Sphere = 2,
        Polytope = 3,
    };

    enum class JointType : uint16_t
    {
        Spherical = 0,
        Shoulder = 1,
        Weld = 2,
        Revolute = 3,
        Prismatic = 4,
        Distance = 5,
    };

#pragma pack(push, 1)

    /// A joint's or a box's frame: three axis rows then the origin, in the space of the body it hangs on, as the
    /// client's C44Matrix rows a, b, c, d without their fourth column (v' = v * M).
    struct Frame
    {
        float x[3];      // 0x00
        float y[3];      // 0x0C
        float z[3];      // 0x18
        float origin[3]; // 0x24
    };

    /// BODY (0x1C bytes before PHYS version 2, 0x20 from it) and BDY2 (0x20): `unk1C` is the tail the longer size
    /// adds. The bone is at offset 0x10 and the shape index and count are 32-bit.
    struct BodyV1
    {
        uint16_t type;       // 0x00  0: the rig's root, 1: dynamic, others as read
        uint16_t _pad02;     // 0x02
        float    position[3]; // 0x04  in the model's space
        uint16_t bone;       // 0x10  the model bone the body moves
        uint16_t _pad12;     // 0x12
        int32_t  shapeIndex; // 0x14  its first shape
        int32_t  shapeCount; // 0x18
        float    unk1C;      // 0x1C  BDY2 and BODY from version 2; default 1
    };

    /// BDY3 (0x2C bytes) and BDY4 (0x30): `x2C` is BDY4's tail. The bone moved to offset 2.
    struct BodyV3
    {
        uint16_t type;        // 0x00
        uint16_t bone;        // 0x02
        float    position[3]; // 0x04
        uint16_t shapeIndex;  // 0x10  its first shape
        uint16_t _pad12;      // 0x12
        uint32_t shapeCount;  // 0x14  0: a root without shape
        float    unk18;       // 0x18  default 1
        float    unk1C;       // 0x1C  default 1
        float    drag;        // 0x20  default 0
        float    unk24;       // 0x24  0: the body follows its bone (not kinematic)
        float    unk28;       // 0x28  default 0.9
        uint32_t x2C;         // 0x2C  BDY4; default 0
    };

    /// SHAP (0x14 bytes) and SHP2 (0x20): the fields from `x14` on are SHP2's.
    struct Shape
    {
        int16_t  type;        // 0x00  ShapeType
        int16_t  index;       // 0x02  into its kind's array
        uint32_t unk04;       // 0x04
        float    friction;    // 0x08
        float    restitution; // 0x0C
        float    density;     // 0x10
        uint32_t x14;         // 0x14  default 0
        float    x18;         // 0x18  default 1
        uint16_t x1C;         // 0x1C
        uint16_t x1E;         // 0x1E
    };

    /// BOXS (0x3C bytes).
    struct Box
    {
        Frame frame;     // 0x00
        float c[3];      // 0x30
    };

    /// CAPS (0x1C bytes): the segment's ends in the body's space, then the radius.
    struct Capsule
    {
        float a[3];   // 0x00
        float b[3];   // 0x0C
        float radius; // 0x18
    };

    /// SPHS (0x10 bytes).
    struct Sphere
    {
        float centre[3]; // 0x00
        float radius;    // 0x0C
    };

    /// One polytope's header in PLYT (0x50 bytes). PLYT is a u32 count, then that many headers, then for each
    /// polytope in order its data (PolytopeDataSize bytes: the vertices, then the planes, then the nodes).
    struct PolytopeHeader
    {
        uint32_t vertexCount;  // 0x00
        uint32_t _u04[3];      // 0x04
        uint32_t planeCount;   // 0x10
        uint32_t _u14[5];      // 0x14
        uint32_t nodeCount;    // 0x28
        uint32_t _u2C[3];      // 0x2C
        float    unk38[6];     // 0x38
    };

    /// JOIN (0x10 bytes): a joint's two bodies and the record of its kind.
    struct Joint
    {
        uint32_t bodyA; // 0x00  the parent in every shipped file
        uint32_t bodyB; // 0x04
        uint32_t unk08; // 0x08
        uint16_t type;  // 0x0C  JointType
        uint16_t index; // 0x0E  into its kind's array
    };

    /// WELJ (0x68 bytes), WLJ2 (0x70), WLJ3 (0x74): each adds fields at the end.
    struct Weld
    {
        Frame a;                       // 0x00
        Frame b;                       // 0x30
        float angularFrequencyHz;      // 0x60
        float angularDampingRatio;     // 0x64
        float linearFrequencyHz;       // 0x68  WLJ2
        float linearDampingRatio;      // 0x6C  WLJ2
        float unk70;                   // 0x70  WLJ3
    };

    /// SPHJ (0x1C bytes).
    struct Spherical
    {
        float anchorA[3];     // 0x00
        float anchorB[3];     // 0x0C
        float frictionTorque; // 0x18
    };

    /// SHOJ (0x74 bytes whatever the file's version), SHJ2 (0x7C). Angles are as stored (degrees in the shipped files).
    struct Shoulder
    {
        Frame    a;                  // 0x00
        Frame    b;                  // 0x30
        float    lowerTwistAngle;    // 0x60
        float    upperTwistAngle;    // 0x64
        float    coneAngle;          // 0x68
        float    maxMotorTorque;     // 0x6C
        uint32_t motorMode;          // 0x70
        float    motorFrequencyHz;   // 0x74  SHJ2
        float    motorDampingRatio;  // 0x78  SHJ2
    };

    /// REVJ (0x70 bytes), REV2 (0x78).
    struct Revolute
    {
        Frame    a;                  // 0x00
        Frame    b;                  // 0x30
        float    lowerAngle;         // 0x60
        float    upperAngle;         // 0x64
        float    maxMotorTorque;     // 0x68
        uint32_t motorMode;          // 0x6C  1: position, 2: velocity
        float    motorFrequencyHz;   // 0x70  REV2
        float    motorDampingRatio;  // 0x74  REV2
    };

    /// PRSJ (0x78 bytes), PRS2 (0x80).
    struct Prismatic
    {
        Frame    a;                  // 0x00
        Frame    b;                  // 0x30
        float    lowerLimit;         // 0x60
        float    upperLimit;         // 0x64
        float    unk68;              // 0x68
        float    maxMotorForce;      // 0x6C
        float    unk70;              // 0x70
        uint32_t motorMode;          // 0x74
        float    motorFrequencyHz;   // 0x78  PRS2
        float    motorDampingRatio;  // 0x7C  PRS2
    };

    /// DSTJ (0x1C bytes).
    struct Distance
    {
        float anchorA[3];      // 0x00
        float anchorB[3];      // 0x0C
        float distanceFactor;  // 0x18
    };

#pragma pack(pop)

    static_assert(sizeof(Frame) == 0x30, "Frame");
    static_assert(sizeof(BodyV1) == 0x20 && offsetof(BodyV1, shapeIndex) == 0x14, "BodyV1");
    static_assert(sizeof(BodyV3) == 0x30 && offsetof(BodyV3, shapeCount) == 0x14 && offsetof(BodyV3, x2C) == 0x2C, "BodyV3");
    static_assert(sizeof(Shape) == 0x20 && offsetof(Shape, x14) == 0x14, "Shape");
    static_assert(sizeof(Box) == 0x3C && sizeof(Capsule) == 0x1C && sizeof(Sphere) == 0x10, "shapes");
    static_assert(sizeof(PolytopeHeader) == 0x50 && offsetof(PolytopeHeader, nodeCount) == 0x28, "PolytopeHeader");
    static_assert(sizeof(Joint) == 0x10 && offsetof(Joint, type) == 0x0C, "Joint");
    static_assert(sizeof(Weld) == 0x74 && sizeof(Spherical) == 0x1C && sizeof(Distance) == 0x1C, "joints");
    static_assert(sizeof(Shoulder) == 0x7C && sizeof(Revolute) == 0x78 && sizeof(Prismatic) == 0x80, "limit joints");

    /// The bytes of a polytope's data after the headers: 12 per vertex, 17 per plane, 4 per node.
    constexpr uint64_t PolytopeDataSize(const PolytopeHeader& header)
    {
        return uint64_t(header.vertexCount) * 12 + uint64_t(header.planeCount) * 17 + uint64_t(header.nodeCount) * 4;
    }

    /// The record sizes of the shorter versions of a chunk that grows (the longer ones are sizeof the structs above).
    inline constexpr uint32_t kBodyV1ShortSize = 0x1C, kBodyV3ShortSize = 0x2C;
    inline constexpr uint32_t kShapeShortSize = 0x14, kWeldShortSize = 0x68, kWeldMidSize = 0x70;
    inline constexpr uint32_t kRevoluteShortSize = 0x70, kPrismaticShortSize = 0x78, kShoulderShortSize = 0x74;

    namespace tables
    {
        constexpr ChunkInfo Row(const char (&tag)[5], uint16_t from, uint16_t to, uint32_t recordSize, uint32_t fixedSize,
                                const char* name)
        {
            return {FileKind::Phys, Scope::Chunk, Tag(tag), from, to, recordSize, fixedSize, CountOf::None, false, false, name};
        }

        /// A chunk whose layout does not depend on the file's version.
        constexpr ChunkInfo Row(const char (&tag)[5], uint32_t recordSize, uint32_t fixedSize, const char* name)
        {
            return Row(tag, 0, kAnyVersion, recordSize, fixedSize, name);
        }
    }

    /// The chunks of a physics file, by the PHYS version a row holds for (0 to 6 in the files this table describes;
    /// only BODY's record size depends on it). Chunks of a tag not listed are skipped.
    inline constexpr std::array kPhysChunks{
        tables::Row("PHYS", 0, 2, "PhysicsVersion"),
        tables::Row("PHYT", 0, 4, "PhysicsType"),
        tables::Row("PHYV", 4, 0, "PhysicsTuning"), // floats, six to an entry
        tables::Row("BODY", 0, 1, kBodyV1ShortSize, 0, "Bodies"),
        tables::Row("BODY", 2, kAnyVersion, sizeof(BodyV1), 0, "Bodies"),
        tables::Row("BDY2", sizeof(BodyV1), 0, "BodiesV2"),
        tables::Row("BDY3", kBodyV3ShortSize, 0, "BodiesV3"),
        tables::Row("BDY4", sizeof(BodyV3), 0, "BodiesV4"),
        tables::Row("SHAP", kShapeShortSize, 0, "Shapes"),
        tables::Row("SHP2", sizeof(Shape), 0, "ShapesV2"),
        tables::Row("BOXS", sizeof(Box), 0, "Boxes"),
        tables::Row("CAPS", sizeof(Capsule), 0, "Capsules"),
        tables::Row("SPHS", sizeof(Sphere), 0, "Spheres"),
        tables::Row("PLYT", 0, 0, "Polytopes"), // a count, headers, then each one's data
        tables::Row("JOIN", sizeof(Joint), 0, "Joints"),
        tables::Row("WELJ", kWeldShortSize, 0, "WeldJoints"),
        tables::Row("WLJ2", kWeldMidSize, 0, "WeldJointsV2"),
        tables::Row("WLJ3", sizeof(Weld), 0, "WeldJointsV3"),
        tables::Row("SPHJ", sizeof(Spherical), 0, "SphericalJoints"),
        tables::Row("SHOJ", kShoulderShortSize, 0, "ShoulderJoints"),
        tables::Row("SHJ2", sizeof(Shoulder), 0, "ShoulderJointsV2"),
        tables::Row("PRSJ", kPrismaticShortSize, 0, "PrismaticJoints"),
        tables::Row("PRS2", sizeof(Prismatic), 0, "PrismaticJointsV2"),
        tables::Row("REVJ", kRevoluteShortSize, 0, "RevoluteJoints"),
        tables::Row("REV2", sizeof(Revolute), 0, "RevoluteJointsV2"),
        tables::Row("DSTJ", sizeof(Distance), 0, "DistanceJoints"),
    };
}
