/* Models made of a tree of nodes, each with a matrix of its own, and their matrices and vectors. */

#include "global.h"
#include "gfx/t3d_model.h"
#include "struct/vec.h"
#include "system/heap.h"
#include "system/ram_routines.h"

/* ==========================================================================
 * Vectors and their arithmetic
 * ========================================================================== */

Vector::Vector()
{
    zero();
}

Vector::Vector(s32 x, s32 y, s32 z)
{
    this->x = x;
    this->y = y;
    this->z = z;
}

Vector::Vector(const Vector &v)
{
    *this = v;
}

Vector::~Vector() {}

void Vector::operator=(const Vector &v)
{
    x = v.x;
    y = v.y;
    z = v.z;
}

Vector Vector::operator+(const Vector &v) const
{
    return Vector(x + v.x, y + v.y, z + v.z);
}

void Vector::operator+=(const Vector &v)
{
    x += v.x;
    y += v.y;
    z += v.z;
}

Vector Vector::operator-(const Vector &v) const
{
    return Vector(x - v.x, y - v.y, z - v.z);
}

void Vector::operator-=(const Vector &v)
{
    x -= v.x;
    y -= v.y;
    z -= v.z;
}

Vector Vector::operator-() const
{
    return Vector(-x, -y, -z);
}

Vector Vector::operator*(const Vector &v) const
{
    return Vector(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x);
}

Vector &Vector::operator*=(const Vector &v)
{
    *this = *this * v;
    return *this;
}

/* scale is a whole number. */
Vector Vector::operator*(s32 scale) const
{
    return Vector(x * scale, y * scale, z * scale);
}

/* scale: 0x100 leaves the vector as it is */
Vector &Vector::operator*=(s32 scale)
{
    x = DIV(x * scale, 0x100);
    y = DIV(y * scale, 0x100);
    z = DIV(z * scale, 0x100);
    return *this;
}

void Vector::zero()
{
    x = 0;
    y = 0;
    z = 0;
}

s32 Vector::dot(const Vector &v) const
{
    return x * v.x + y * v.y + z * v.z;
}

/* Sets the vector to a x b. */
Vector &Vector::cross(const Vector &a, const Vector &b)
{
    *this = a * b;
    return *this;
}

Vector &Vector::cross(const Vector &v)
{
    *this *= v;
    return *this;
}

s32 Vector::length() const
{
    return gSqrt(x * x + y * y + z * z);
}

/* Makes the vector 1.0 (0x100) long. */
void Vector::normalize()
{
    s32 invLength = DIV(0x100 * 0x100, gSqrt(x * x + y * y + z * z));

    x = DIV(x * invLength, 0x100);
    y = DIV(y * invLength, 0x100);
    z = DIV(z * invLength, 0x100);
}

Vector &Vector::operator*=(const Mat4 &m)
{
    *this = *this * m;
    return *this;
}

/* The translation is in the last row of the matrix. */
Vector Vector::operator*(const Mat4 &mat) const
{
    Vector result;

    result.x = x * mat.m[0] + y * mat.m[4] + z * mat.m[8] + mat.m[12];
    result.y = x * mat.m[1] + y * mat.m[5] + z * mat.m[9] + mat.m[13];
    result.z = x * mat.m[2] + y * mat.m[6] + z * mat.m[10] + mat.m[14];
    return result;
}

/* ==========================================================================
 * Matrices: building and multiplying
 * ========================================================================== */

Mat4::Mat4()
{
    set_identity();
}

Mat4::Mat4(const Mat4 &mat)
{
    m[0] = mat.m[0];
    m[1] = mat.m[1];
    m[2] = mat.m[2];
    m[3] = mat.m[3];

    m[4] = mat.m[4];
    m[5] = mat.m[5];
    m[6] = mat.m[6];
    m[7] = mat.m[7];

    m[8] = mat.m[8];
    m[9] = mat.m[9];
    m[10] = mat.m[10];
    m[11] = mat.m[11];

    m[12] = mat.m[12];
    m[13] = mat.m[13];
    m[14] = mat.m[14];
    m[15] = mat.m[15];
}

Mat4::Mat4(s32 m0, s32 m1, s32 m2, s32 m3, s32 m4, s32 m5, s32 m6, s32 m7, s32 m8, s32 m9, s32 m10, s32 m11,
           s32 m12, s32 m13, s32 m14, s32 m15)
{
    m[0] = m0;
    m[1] = m1;
    m[2] = m2;
    m[3] = m3;

    m[4] = m4;
    m[5] = m5;
    m[6] = m6;
    m[7] = m7;

    m[8] = m8;
    m[9] = m9;
    m[10] = m10;
    m[11] = m11;

    m[12] = m12;
    m[13] = m13;
    m[14] = m14;
    m[15] = m15;
}

Mat4::~Mat4() {}

void Mat4::operator=(const Mat4 &mat)
{
    m[0] = mat.m[0];
    m[1] = mat.m[1];
    m[2] = mat.m[2];
    m[3] = mat.m[3];

    m[4] = mat.m[4];
    m[5] = mat.m[5];
    m[6] = mat.m[6];
    m[7] = mat.m[7];

    m[8] = mat.m[8];
    m[9] = mat.m[9];
    m[10] = mat.m[10];
    m[11] = mat.m[11];

    m[12] = mat.m[12];
    m[13] = mat.m[13];
    m[14] = mat.m[14];
    m[15] = mat.m[15];
}

Mat4 Mat4::operator+(const Mat4 &mat) const
{
    return Mat4(m[0] + mat.m[0], m[1] + mat.m[1], m[2] + mat.m[2], m[3] + mat.m[3], m[4] + mat.m[4],
                m[5] + mat.m[5], m[6] + mat.m[6], m[7] + mat.m[7], m[8] + mat.m[8], m[9] + mat.m[9],
                m[10] + mat.m[10], m[11] + mat.m[11], m[12] + mat.m[12], m[13] + mat.m[13], m[14] + mat.m[14],
                m[15] + mat.m[15]);
}

Mat4 Mat4::operator*(const Mat4 &mat) const
{
    return Mat4(m[0] * mat.m[0] + m[1] * mat.m[4] + m[2] * mat.m[8] + m[3] * mat.m[12],
                m[0] * mat.m[1] + m[1] * mat.m[5] + m[2] * mat.m[9] + m[3] * mat.m[13],
                m[0] * mat.m[2] + m[1] * mat.m[6] + m[2] * mat.m[10] + m[3] * mat.m[14],
                m[0] * mat.m[3] + m[1] * mat.m[7] + m[2] * mat.m[11] + m[3] * mat.m[15],
                m[4] * mat.m[0] + m[5] * mat.m[4] + m[6] * mat.m[8] + m[7] * mat.m[12],
                m[4] * mat.m[1] + m[5] * mat.m[5] + m[6] * mat.m[9] + m[7] * mat.m[13],
                m[4] * mat.m[2] + m[5] * mat.m[6] + m[6] * mat.m[10] + m[7] * mat.m[14],
                m[4] * mat.m[3] + m[5] * mat.m[7] + m[6] * mat.m[11] + m[7] * mat.m[15],
                m[8] * mat.m[0] + m[9] * mat.m[4] + m[10] * mat.m[8] + m[11] * mat.m[12],
                m[8] * mat.m[1] + m[9] * mat.m[5] + m[10] * mat.m[9] + m[11] * mat.m[13],
                m[8] * mat.m[2] + m[9] * mat.m[6] + m[10] * mat.m[10] + m[11] * mat.m[14],
                m[8] * mat.m[3] + m[9] * mat.m[7] + m[10] * mat.m[11] + m[11] * mat.m[15],
                m[12] * mat.m[0] + m[13] * mat.m[4] + m[14] * mat.m[8] + m[15] * mat.m[12],
                m[12] * mat.m[1] + m[13] * mat.m[5] + m[14] * mat.m[9] + m[15] * mat.m[13],
                m[12] * mat.m[2] + m[13] * mat.m[6] + m[14] * mat.m[10] + m[15] * mat.m[14],
                m[12] * mat.m[3] + m[13] * mat.m[7] + m[14] * mat.m[11] + m[15] * mat.m[15]);
}

Mat4 &Mat4::operator*=(const Mat4 &mat)
{
    *this = *this * mat;
    return *this;
}

void Mat4::scale(const Vector &v)
{
    scale(v.x, v.y, v.z);
}

void Mat4::rotate_zxy(const Vector &v)
{
    rotate_zxy(v.x, v.y, v.z);
}

void Mat4::rotate_yxz(const Vector &v)
{
    rotate_yxz(v.x, v.y, v.z);
}

void Mat4::translate(const Vector &v)
{
    translate(v.x, v.y, v.z);
}

void Mat4::set_identity()
{
    m[0] = 0x100;
    m[1] = 0;
    m[2] = 0;
    m[3] = 0;
    m[4] = 0;
    m[5] = 0x100;

    m[6] = 0;
    m[7] = 0;
    m[8] = 0;
    m[9] = 0;
    m[10] = 0x100;

    m[11] = 0;
    m[12] = 0;
    m[13] = 0;
    m[14] = 0;
    m[15] = 0x100;
}

void Mat4::scale(s32 x, s32 y, s32 z)
{
    *this *= Mat4(x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 0x100);
}

/* Turns about z, then x, then y. A full turn is 0x100. */
void Mat4::rotate_zxy(s32 angleX, s32 angleY, s32 angleZ)
{
    s32 sinX = gSineTable[angleX & 0xFF] / 64;
    s32 cosX = gCosineTable[angleX & 0xFF] / 64;
    s32 sinY = gSineTable[angleY & 0xFF] / 64;
    s32 cosY = gCosineTable[angleY & 0xFF] / 64;
    s32 sinZ = gSineTable[angleZ & 0xFF] / 64;
    s32 cosZ = gCosineTable[angleZ & 0xFF] / 64;
    Mat4 rotX(0x100, 0, 0, 0, 0, cosX, sinX, 0, 0, -sinX, cosX, 0, 0, 0, 0, 0x100);
    Mat4 rotY(cosY, 0, -sinY, 0, 0, 0x100, 0, 0, sinY, 0, cosY, 0, 0, 0, 0, 0x100);
    Mat4 rotZ(cosZ, sinZ, 0, 0, -sinZ, cosZ, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100);

    *this *= rotZ * rotX * rotY;
}

/* Turns about y, then x, then z. */
void Mat4::rotate_yxz(s32 angleX, s32 angleY, s32 angleZ)
{
    s32 sinX = gSineTable[angleX & 0xFF] / 64;
    s32 cosX = gCosineTable[angleX & 0xFF] / 64;
    s32 sinY = gSineTable[angleY & 0xFF] / 64;
    s32 cosY = gCosineTable[angleY & 0xFF] / 64;
    s32 sinZ = gSineTable[angleZ & 0xFF] / 64;
    s32 cosZ = gCosineTable[angleZ & 0xFF] / 64;
    Mat4 rotX(0x100, 0, 0, 0, 0, cosX, sinX, 0, 0, -sinX, cosX, 0, 0, 0, 0, 0x100);
    Mat4 rotY(cosY, 0, -sinY, 0, 0, 0x100, 0, 0, sinY, 0, cosY, 0, 0, 0, 0, 0x100);
    Mat4 rotZ(cosZ, sinZ, 0, 0, -sinZ, cosZ, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100);

    *this *= rotY * rotX * rotZ;
}

void Mat4::translate(s32 x, s32 y, s32 z)
{
    *this *= Mat4(0x100, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100, 0, x, y, z, 0x100);
}

/* ==========================================================================
 * Nodes of a model: vertices, faces and matrices
 * ========================================================================== */

/* A node without relatives and vertices */
T3dNode::T3dNode()
{
    parent = NULL;
    next = NULL;
    child = NULL;
    scale.zero();
    rot.zero();
    pos.zero();

    vertices = NULL;
    faces = NULL;
    vertexCount = 0;
    faceCount = 0;
}

/* Frees the next sibling and the first child, too. */
T3dNode::~T3dNode()
{
    if (next != NULL)
    {
        delete next;
        next = NULL;
    }

    if (child != NULL)
    {
        delete child;
        child = NULL;
    }

    if (vertices != NULL)
    {
        delete[] vertices;
        vertices = NULL;
    }

    if (faces != NULL)
    {
        delete[] faces;
        faces = NULL;
    }
}

/* Walks the nodes after and below this one, which does nothing. */
void T3dNode::walk()
{
    if (next != NULL)
        next->walk();
    if (child != NULL)
        child->walk();
}

/* Gives a node its vertices and faces, and works out the normals: of a face from its corners, of a vertex as
 * the mean of its faces' normals. */
void T3dNode::load(s32 vertexCount, const u32 *vertices, s32 faceCount, const u16 *const *faces)
{
    s32 i;
    s32 abX, abY, abZ;
    s32 bcX, bcY, bcZ;
    s32 normalX, normalY, normalZ;
    s32 length;
    s32 count;

    this->vertexCount = vertexCount;
    this->vertices = heap_alloc_block(HEAP_EWRAM, vertexCount * sizeof(T3dVertex), "T3DV");

    /* vertices start without a normal and without faces */
    for (i = 0; i < this->vertexCount; i++)
    {
        this->vertices[i].pos.x = ((const Vec3 *)vertices[i])->x;
        this->vertices[i].pos.y = ((const Vec3 *)vertices[i])->y;
        this->vertices[i].pos.z = ((const Vec3 *)vertices[i])->z;
        this->vertices[i].normal.zero();
        this->vertices[i].faceCount = 0;
    }

    this->faceCount = faceCount;
    this->faces = heap_alloc_block(HEAP_EWRAM, faceCount * sizeof(T3dFace), "T3DP");

    /* the faces: their three corners, and the extra value of each */
    for (i = 0; i < this->faceCount; i++)
    {
        u16 a;
        u16 b;
        u16 c;

        this->faces[i].extra = faces[i][3];
        a = this->faces[i].idx[0] = faces[i][0];
        b = this->faces[i].idx[1] = faces[i][1];
        c = this->faces[i].idx[2] = faces[i][2];

        abX = this->vertices[b].pos.x - this->vertices[a].pos.x;
        abY = this->vertices[b].pos.y - this->vertices[a].pos.y;
        abZ = this->vertices[b].pos.z - this->vertices[a].pos.z;
        bcX = this->vertices[c].pos.x - this->vertices[b].pos.x;
        bcY = this->vertices[c].pos.y - this->vertices[b].pos.y;
        bcZ = this->vertices[c].pos.z - this->vertices[b].pos.z;

        /* the normal of a face: the cross product of two of its edges */
        normalX = abY * bcZ - abZ * bcY;
        normalY = abZ * bcX - abX * bcZ;
        normalZ = abX * bcY - abY * bcX;
        length = gSqrt(normalX * normalX + normalY * normalY + normalZ * normalZ);
        normalX /= length;
        normalY /= length;
        normalZ /= length;

        /* the face's normal is kept, and added to each of its corners */
        this->faces[i].normal.x = normalX;
        this->faces[i].normal.y = normalY;
        this->faces[i].normal.z = normalZ;
        this->vertices[a].normal.x += normalX;
        this->vertices[a].normal.y += normalY;
        this->vertices[a].normal.z += normalZ;

        this->vertices[a].faceCount++;
        this->vertices[b].normal.x += normalX;
        this->vertices[b].normal.y += normalY;
        this->vertices[b].normal.z += normalZ;
        this->vertices[b].faceCount++;

        this->vertices[c].normal.x += normalX;
        this->vertices[c].normal.y += normalY;
        this->vertices[c].normal.z += normalZ;
        this->vertices[c].faceCount++;
    }

    for (i = 0; i < this->vertexCount; i++)
    {
        /* the sum of the normals is divided by the number of faces */
        count = this->vertices[i].faceCount;
        if (count != 0)
        {
            this->vertices[i].normal.x /= count;
            this->vertices[i].normal.y /= count;
            this->vertices[i].normal.z /= count;
        }
    }
}

/* Works out the matrices of a node, its siblings and all below it, and puts its vertices onto the screen. The
 * tree is drawn nowhere: the game has no 3D models. */
void T3dNode::update(const Mat4 &parent)
{
    Vector pos;
    s32 i;

    /* the node's own matrix: scale, turn, then move; the parent's comes after */
    local.set_identity();
    local.scale(scale);
    local.rotate_zxy(rot);
    local.translate(this->pos);
    world = local * parent;

    /* each vertex goes into the world and onto the screen; the farther ones are smaller */
    for (i = 0; i < vertexCount; i++)
    {
        s32 scale;

        pos = vertices[i].pos * world;
        scale = DIV(400, pos.z);
        vertices[i].screenX = pos.x * scale + SCREEN_WIDTH / 2;
        vertices[i].screenY = SCREEN_HEIGHT / 2 - pos.y * scale;
    }

    for (i = 0; i < faceCount; i++)
    {
        u16 a = faces[i].idx[0];
        u16 b = faces[i].idx[1];
        u16 c = faces[i].idx[2];

        faces[i].flags = 0;

        /* a face is hidden when a corner is behind the camera or it faces away */
        if (vertices[a].pos.z < 0 || vertices[b].pos.z < 0 || vertices[c].pos.z < 0)
        {
            faces[i].flags |= T3D_FACE_HIDDEN;
        }
        else if ((vertices[a].screenX - vertices[b].screenX) * (vertices[c].screenY - vertices[a].screenY) -
                     (vertices[a].screenY - vertices[b].screenY) *
                         (vertices[c].screenX - vertices[a].screenX) >
                 0)
        {
            faces[i].flags |= T3D_FACE_HIDDEN;
        }
        else
        {
            /* a visible face's depth is the sum of its corners' z */
            faces[i].depth = (vertices[a].pos.z + vertices[b].pos.z + vertices[c].pos.z) << 8;
        }
    }

    /* the siblings and then the children are updated after this node */
    if (next != NULL)
        next->update(world); /* BUG: a sibling should start from `parent`, too */
    if (child != NULL)
        child->update(world);
}

T3dCamera::T3dCamera() {}

T3dCamera::~T3dCamera() {}

void T3dCamera::update() {}

T3dLight::T3dLight() {}

T3dLight::~T3dLight() {}

void T3dLight::update() {}

/* ==========================================================================
 * Whole models: the root and their update
 * ========================================================================== */

T3dModel::T3dModel()
{
    camera = new (HEAP_EWRAM, "T3DC", false) T3dCamera;
    light = new (HEAP_EWRAM, "T3DL", false) T3dLight;
    nodeCount = 0;
    root = new (HEAP_EWRAM, "T3DF", false) T3dNode;
}

T3dModel::~T3dModel()
{
    if (camera != NULL)
    {
        delete camera;
        camera = NULL;
    }

    if (light != NULL)
    {
        delete light;
        light = NULL;
    }

    if (root != NULL)
    {
        delete root;
        nodeCount = 0;
        root = NULL;
    }
}

/* Adds node as the last child of the tree's root (or as the root when the tree is empty) and counts it. */
void T3dModel::add_node(T3dNode *node)
{
    if (root == NULL)
    {
        root = node;
        node->parent = NULL;
    }
    else
    {
        T3dNode *last = root->child;

        if (last == NULL)
        {
            root->child = node;
            root->child->parent = root;
        }
        else
        {
            while (last->next != NULL)
                last = last->next;

            last->next = node;
            node->parent = last->parent;
        }
    }

    nodeCount++;
}

/* Updates the model's nodes: their matrices start from the camera's, or from the identity without a
 * camera. */
void T3dModel::update()
{
    Mat4 base;

    base.set_identity();
    if (camera != NULL)
        base = camera->matrix;
    if (root != NULL)
        root->update(base);
}

/* Walks the nodes below the model's root, which does nothing. */
void T3dModel::walk()
{
    if (root != NULL)
        root->walk();
}
