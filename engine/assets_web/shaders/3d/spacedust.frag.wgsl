diagnostic(off, derivative_uniformity);
var<private> outFragColor: vec4<f32>;
var<private> inColor_1: vec4<f32>;

fn main_1() {
    let _e2 = inColor_1;
    outFragColor = _e2;
    return;
}

@fragment
fn main(@location(0) inColor: vec4<f32>) -> @location(0) vec4<f32> {
    inColor_1 = inColor;
    main_1();
    let _e3 = outFragColor;
    return _e3;
}
