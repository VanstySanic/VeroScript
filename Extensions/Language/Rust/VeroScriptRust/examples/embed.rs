// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use veroscript::{NativeType, Parameter, Result, RunMode, Scalar, Session, sys};

fn main() -> Result<()> {
	let integer = NativeType::new(sys::VS_INTEROP_NATIVE_INT32);
	let mut session = Session::new()?;
	session.register_function(
		"host_double",
		&integer,
		&[Parameter::new("value", integer.clone())],
		|call, output| {
			let input = call.argument(0)?.i32()?;
			output.set(Scalar::I32(input.saturating_mul(2)))
		},
	)?;
	session.load_source("int main() { return host_double(21); }", "embed.vs")?;
	let result = session.run(RunMode::Script)?;
	println!("{}", result.exit_code);
	Ok(())
}
