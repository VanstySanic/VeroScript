pub struct Counter {
    pub count: i32,
    pub label: String,
}

impl Counter {
    pub fn new(count: i32) -> Self {
        Self { count, label: "counter".to_owned() }
    }

    pub fn add(&mut self, amount: i32) -> i32 {
        self.count += amount;
        self.count
    }

    pub fn label_text(&self) -> &str {
        self.label.as_str()
    }

    pub fn answer() -> i32 {
        42
    }
}

pub fn bump(value: &mut i32) {
    *value += 1;
}

pub fn combine(left: &Counter, right: &Counter) -> i32 {
    left.count + right.count
}

pub fn letters(text: &str) -> i32 {
    text.chars().count() as i32
}

pub fn append_marker(text: &mut String) -> &str {
    text.push('!');
    text.as_str()
}
