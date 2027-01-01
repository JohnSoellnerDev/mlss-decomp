#ifndef GUARD_GFX_T3D_MODEL_H
#define GUARD_GFX_T3D_MODEL_H

#include "global.h"

class Mat4;

/* A vector, 24.8 fixed point */
class Vector
{
public:
    s32 x;
    s32 y;
    s32 z;
    s32 w; /* never used */

    Vector();
    Vector(s32 x, s32 y, s32 z);
    Vector(const Vector &v);
    virtual ~Vector();

    /* Adding and subtracting */
    void operator=(const Vector &v);
    Vector operator+(const Vector &v) const;
    void operator+=(const Vector &v);
    Vector operator-(const Vector &v) const;
    void operator-=(const Vector &v);
    Vector operator-() const;

    /* Multiplying by a vector or a number */
    Vector operator*(const Vector &v) const; /* the cross product */
    Vector &operator*=(const Vector &v);
    Vector operator*(s32 scale) const;
    Vector &operator*=(s32 scale);

    /* Multiplying by a matrix */
    Vector &operator*=(const Mat4 &m);
    Vector operator*(const Mat4 &m) const;

    /* Zero, dot and cross products, and the length */
    void zero();
    s32 dot(const Vector &v) const;
    Vector &cross(const Vector &a, const Vector &b);
    Vector &cross(const Vector &v);
    s32 length() const;
    void normalize();
};

/* A 4x4 matrix, row by row, 24.8 fixed point */
class Mat4
{
public:
    s32 m[16];

    Mat4();
    Mat4(const Mat4 &mat);
    Mat4(s32 m0, s32 m1, s32 m2, s32 m3, s32 m4, s32 m5, s32 m6, s32 m7, s32 m8, s32 m9, s32 m10, s32 m11,
         s32 m12, s32 m13, s32 m14, s32 m15);
    virtual ~Mat4();

    /* Copying and adding */
    void operator=(const Mat4 &mat);
    Mat4 operator+(const Mat4 &mat) const;

    /* Multiplying two matrices, and the identity */
    Mat4 operator*(const Mat4 &mat) const;
    Mat4 &operator*=(const Mat4 &mat);
    void set_identity();

    /* Scaling, rotating and moving by a vector */
    void scale(const Vector &v);
    void rotate_zxy(const Vector &v);
    void rotate_yxz(const Vector &v);
    void translate(const Vector &v);

    /* Scaling, rotating and moving by numbers */
    void scale(s32 x, s32 y, s32 z);
    void rotate_zxy(s32 angleX, s32 angleY, s32 angleZ);
    void rotate_yxz(s32 angleX, s32 angleY, s32 angleZ);
    void translate(s32 x, s32 y, s32 z);
};

struct T3dVertex
{
    Vector pos;
    Vector normal; /* the mean of its faces' normals */
    s32 screenX;
    s32 screenY;
    s32 faceCount; /* faces that share the vertex */
};

#define T3D_FACE_HIDDEN 0x10 /* T3dFace.flags: behind the camera or seen from behind */

struct T3dFace
{
    u32 flags;
    u16 idx[3]; /* its vertices */
    u16 extra;  /* the fourth number of its data; nothing reads it */
    s32 depth;
    Vector normal;
};

/* A node of the tree that makes up a 3D model */
class T3dNode
{
public:
    /* Where it is in the tree */
    T3dNode *parent;
    T3dNode *next;  /* sibling */
    T3dNode *child; /* the first one */

    /* Its transform */
    Vector scale;
    Vector rot;
    Vector pos;
    Mat4 local;
    Mat4 world;

    /* Its vertices and faces */
    s32 vertexCount;
    T3dVertex *vertices;
    s32 faceCount;
    T3dFace *faces;

    T3dNode();
    ~T3dNode();

    /* Loading and walking the tree */
    void load(s32 vertexCount, const u32 *vertices, s32 faceCount, const u16 *const *faces);
    void walk();
    void update(const Mat4 &parent);
};

/* The camera and the light are only made and freed; nothing uses their vectors, whose names are guesses. */
class T3dCamera
{
public:
    u8 filler0[0x8 - 0x0]; /* not even the constructor and the destructor touch these words */
    Vector pos;
    Vector rot;
    Vector target;
    Vector up;
    Mat4 matrix; /* of the view */

    T3dCamera();
    ~T3dCamera();
    void update();
};

class T3dLight
{
public:
    u8 filler0[0x4 - 0x0]; /* not even the constructor and the destructor touch this word */
    Vector pos;
    Vector rot;
    Vector target;
    Mat4 matrix;

    T3dLight();
    ~T3dLight();
    void update();
};

class T3dModel
{
public:
    T3dCamera *camera;
    T3dLight *light;
    s32 nodeCount;
    T3dNode *root;
    Mat4 matrix;

    T3dModel();
    ~T3dModel();
    void add_node(T3dNode *node);
    void update();
    void walk();
};

#endif /* GUARD_GFX_T3D_MODEL_H */
