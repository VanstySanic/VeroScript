mod sample {
    include!("host.rs");
}

mod generated {
    include!("generated/bindings.rs");
}

fn main() -> veroscript::Result<()> {
    let mut session = veroscript::Session::new()?;
    let types = generated::register(&mut session)?;
    let existing = types.Counter().value(std::sync::RwLock::new(sample::Counter::new(17)))?;
    session.load_source(r#"
int exercise(Counter existing) {
    Counter counter = Counter(11);
    counter.count = 15;
    counter.label = "样例";
    int n = 1;
    bump(ref n);
    if (n != 2 || counter.add(n) != 17 || counter.count != 17)
        return -1;
    if (combine(counter, existing) != 34 || counter.label_text() != "样例")
        return -2;
    string text = counter.label;
    if (letters(ref text) != 2)
        return -3;
    string result = append_marker(ref text);
    if (result != "样例!" || text != result)
        return -4;
    return Counter::answer();
}
"#, "generated-bindings.vs")?;
    assert_eq!(session.call("exercise", &mut [existing])?.as_ref().i32()?, 42);
    Ok(())
}
