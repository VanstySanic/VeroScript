# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

require "json"

package = JSON.parse(File.read(File.join(__dir__, "package.json")))

Pod::Spec.new do |s|
	s.name         = "VeroScriptReactNative"
	s.version      = package["version"]
	s.summary      = package["description"]
	s.homepage     = "https://github.com/VanstySanic/VeroScript"
	s.license      = package["license"]
	s.authors      = "VanstySanic"

	# React Native 0.76+ requires iOS 15.1 minimum deployment target.
	s.platforms    = { :ios => "15.1" }
	s.source       = { :git => "https://github.com/VanstySanic/VeroScript.git", :tag => "v#{s.version}" }

	s.source_files = "cpp/**/*.{h,cpp}", "ios/**/*.{h,m,mm}"
	s.public_header_files = "cpp/**/*.h"
	s.libraries    = "c++"
	s.pod_target_xcconfig = {
		"CLANG_CXX_LANGUAGE_STANDARD" => "c++17",
		"GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) VS_INTEROP_STATIC=1",
	}

	if respond_to?(:install_modules_dependencies, true)
		install_modules_dependencies(s)
	else
		s.dependency "React-Core"
	end
end
