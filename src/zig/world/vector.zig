/// Three floats of a position, a direction or rotation angles: D3VECTOR's layout, so that C passes one where the
/// engine takes a D3VECTOR.
pub const Vector = extern struct {
    pub const c_name = "WVECTOR";
    pub const c_by_value = true;

    x: f32,
    y: f32,
    z: f32,
};
