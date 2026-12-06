#[derive(Clone, Copy)]
pub struct Point {
    pub horizontal: i32,
    pub vertical: i32,
}

fn twice(n: i32) -> i32 {
    n * 2
}

pub fn main() -> i32 {
    let mut pair = Point {
        horizontal: 7,
        vertical: 0,
    };
    for index in 0..4 {
        pair.vertical += index;
    }
    let threshold = if pair.vertical == 6 { 5 } else { 0 };
    if pair.horizontal > threshold {
        twice(pair.horizontal + pair.vertical + 8)
    } else {
        0
    }
}
