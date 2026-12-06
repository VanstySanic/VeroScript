// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

use crate::{Error, Result, Session, package::Buffer, runtime_info, sys};
use std::ptr::{self, NonNull};

pub type AotFactory = unsafe extern "C" fn(
	*mut *mut sys::vs_interop_aot_program,
	*mut *mut sys::vs_interop_buffer,
) -> u32;

pub struct AotProgram(NonNull<sys::vs_interop_aot_program>);

impl AotProgram {
	/// # Safety
	/// The factory must implement the current Interop contract. Its code and the
	/// code it registers must remain loaded through every attached session.
	pub unsafe fn from_static_factory(factory: AotFactory) -> Result<Self> {
		runtime_info()?;
		let (mut program, mut error) = (ptr::null_mut(), ptr::null_mut());
		let status = unsafe { factory(&mut program, &mut error) };
		let program = NonNull::new(program).map(Self);
		let error = unsafe { Buffer::from_raw(error) };
		if status != sys::VS_INTEROP_STATUS_OK {
			let detail = error.and_then(|value| value.text().ok());
			return Err(Error::new(
				status,
				detail.unwrap_or_else(|| "create Core AOT program".to_owned()),
			));
		}
		program.ok_or_else(|| Error::unexpected("AOT factory returned a null program"))
	}
}

impl Drop for AotProgram {
	fn drop(&mut self) {
		unsafe { sys::vs_interop_aot_program_release(self.0.as_ptr()) };
	}
}

impl Session {
	pub fn set_aot_program(&mut self, program: Option<&AotProgram>) -> Result<()> {
		let program = program.map_or(ptr::null(), |value| value.0.as_ptr().cast_const());
		let status = unsafe { sys::vs_interop_session_set_aot_program(self.as_raw(), program) };
		self.check_status(status, "attach Core AOT program")
	}
}
