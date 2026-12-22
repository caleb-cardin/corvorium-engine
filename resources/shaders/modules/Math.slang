// Copyright © 2026 Caleb Cardin. All rights reserved.
module Math;

public typealias Vector2 = vector<float, 2>;
public typealias Vector3 = vector<float, 3>;
public typealias Vector4 = vector<float, 4>;

public typealias Matrix2 = matrix<float, 2, 2>;
public typealias Matrix3 = matrix<float, 3, 3>;
public typealias Matrix4 = matrix<float, 4, 4>;

public Matrix2 Identity2() {
    return {
        1, 0,
        0, 1
    };
}

public Matrix3 Identity3() {
    return {
        1, 0, 0,
        0, 1, 0,
        0, 0, 1
    };
}

public Matrix4 Identity4() {
    return {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };
}

public Matrix4 Translation(Vector3 Vec) {
    return {
        1, 0, 0, Vec.x,
        0, 1, 0, Vec.y,
        0, 0, 1, Vec.z,
        0, 0, 0, 1
    };
}
