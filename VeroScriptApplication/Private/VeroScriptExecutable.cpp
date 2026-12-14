// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptExecutable.h"
#include "ApplicationInternal.h"
#include <array>
#include <cstring>
#include <fstream>

namespace VeroScript::Application
{
	using namespace Detail;
	namespace
	{
		constexpr std::array<std::uint8_t, 16> Magic{'V', 'e', 'r', 'o', 'S', 'c', 'r', 'i', 'p', 't', 'A', 'p', 'p', 0, 1, 1};
		constexpr std::size_t FooterSize = 96;
		std::uint64_t Number(const std::uint8_t* P, unsigned Size)
		{
			std::uint64_t N = 0;
			for (unsigned I = 0; I < Size; ++I)
			{
				N |= static_cast<std::uint64_t>(P[I]) << (I * 8);
			}
			return N;
		}
		void Put(std::uint8_t* P, std::uint64_t N)
		{
			for (unsigned I = 0; I < 8; ++I)
			{
				P[I] = static_cast<std::uint8_t>(N >> (I * 8));
			}
		}
		std::uint64_t ContentEnd(std::ifstream& Input, std::uint64_t Size, bool RequireUnsigned)
		{
			const auto ReadAt = [&](std::uint64_t Offset, std::size_t N)
			{
				if (Offset > Size || N > Size - Offset)
				{
					Fail("executable-bounds", "native executable contains an invalid range");
				}
				std::vector<std::uint8_t> B(N);
				Input.clear();
				Input.seekg(static_cast<std::streamoff>(Offset));
				if (!Input.read(reinterpret_cast<char*>(B.data()), static_cast<std::streamsize>(N)))
				{
					Fail("executable-read", "cannot read native executable");
				}
				return B;
			};
			const auto Header = ReadAt(0, 64);
			if (Header[0] == 0x7f && Header[1] == 'E' && Header[2] == 'L' && Header[3] == 'F')
			{
				if ((Header[4] != 1 && Header[4] != 2) || (Header[5] != 1 && Header[5] != 2) || Header[6] != 1)
				{
					Fail("executable-elf", "invalid ELF class, byte order or version");
				}
				const auto Field = [&](std::size_t Offset, unsigned N)
				{
					std::uint64_t V = 0;
					for (unsigned I = 0; I < N; ++I)
					{
						V |= static_cast<std::uint64_t>(Header[Offset + I]) << ((Header[5] == 1 ? I : N - 1 - I) * 8);
					}
					return V;
				};
				const bool Wide = Header[4] == 2;
				const auto Type = Field(16, 2), PhOff = Field(Wide ? 32 : 28, Wide ? 8 : 4);
				const auto PhSize = Field(Wide ? 54 : 42, 2), PhCount = Field(Wide ? 56 : 44, 2);
				if ((Type != 2 && Type != 3) || !Field(18, 2) || Field(20, 4) != 1 || Field(Wide ? 52 : 40, 2) != (Wide ? 64 : 52) ||
				    !PhCount || PhSize < (Wide ? 56u : 32u) || PhOff > Size || PhCount > (Size - PhOff) / PhSize)
				{
					Fail("executable-elf", "invalid ELF executable header or program table");
				}
				return Size;
			}
			if (Header[0] != 'M' || Header[1] != 'Z')
			{
				Fail("executable-platform", "this envelope provider supports PE and ELF bootstraps");
			}
			const auto PE = Number(Header.data() + 60, 4);
			const auto FileHeader = ReadAt(PE, 26);
			if (std::memcmp(FileHeader.data(), "PE\0\0", 4) != 0)
			{
				Fail("executable-pe", "invalid PE signature");
			}
			const auto OptionalSize = Number(FileHeader.data() + 20, 2);
			const auto Optional = ReadAt(PE + 24, static_cast<std::size_t>(OptionalSize));
			if (Optional.size() < 2)
			{
				Fail("executable-pe", "truncated PE optional header");
			}
			const auto Bits = Number(Optional.data(), 2);
			const std::size_t Directory = Bits == 0x20b ? 112 : Bits == 0x10b ? 96
			                                                                  : 0;
			if (!Directory || Optional.size() < Directory + 40 || Number(Optional.data() + Directory - 4, 4) < 5)
			{
				Fail("executable-pe", "unsupported PE optional header");
			}
			const auto Offset = Number(Optional.data() + Directory + 32, 4), Bytes = Number(Optional.data() + Directory + 36, 4);
			if (!Offset && !Bytes) return Size;
			if (RequireUnsigned || !Offset || !Bytes || Offset % 8 || Offset > Size || Bytes != Size - Offset)
			{
				Fail("executable-signature", "PE certificate range is invalid or bootstrap is already signed");
			}
			return Offset;
		}
	}
	bool ReadExecutableApplication(const std::string& Path, std::vector<std::uint8_t>& Out,
	    FDiagnostic& Error, const FLimits& Limits)
	{
		Out.clear();
		try
		{
			Physical(PathUtil::FromUtf8(Path));
			std::ifstream Input(PathUtil::FromUtf8(Path), std::ios::binary | std::ios::ate);
			const auto End = Input ? Input.tellg() : std::streampos{-1};
			if (End < 160 || static_cast<std::uint64_t>(End) > Limits.MaxArchiveBytes + Limits.MaxFileBytes + FooterSize + (32ull << 20))
			{
				Fail("executable-budget", "native application exceeds its size budget");
			}
			const auto Bound = ContentEnd(Input, static_cast<std::uint64_t>(End), false);
			std::array<std::uint8_t, FooterSize> Footer{};
			bool Found = false;
			for (std::uint64_t Padding = 0; Padding < (Bound == static_cast<std::uint64_t>(End) ? 1u : 8u) && Bound >= FooterSize + Padding; ++Padding)
			{
				Input.clear();
				Input.seekg(static_cast<std::streamoff>(Bound - FooterSize - Padding));
				if (Input.read(reinterpret_cast<char*>(Footer.data()), Footer.size()) && std::equal(Magic.begin(), Magic.end(), Footer.begin()))
				{
					std::array<char, 7> Zeros{};
					if (Padding && (!Input.read(Zeros.data(), static_cast<std::streamsize>(Padding)) ||
					                std::any_of(Zeros.begin(), Zeros.begin() + static_cast<std::ptrdiff_t>(Padding), [](char C)
					{
						return C != 0;
					})))
					{
						Fail("executable-padding", "certificate alignment padding must contain zero bytes");
					}
					Input.seekg(static_cast<std::streamoff>(Bound - Padding));
					Found = true;
					break;
				}
			}
			if (!Found)
			{
				Fail("executable-locator", "native executable has no valid application locator");
			}
			const auto Offset = Number(Footer.data() + 16, 8), Size = Number(Footer.data() + 24, 8);
			const auto FooterOffset = static_cast<std::uint64_t>(Input.tellg()) - FooterSize;
			if (!Size || Size > Limits.MaxArchiveBytes || Offset < 64 || Offset > FooterOffset || Size != FooterOffset - Offset)
			{
				Fail("executable-bounds", "application locator has an invalid payload range");
			}
			Out.resize(static_cast<std::size_t>(Size));
			Input.seekg(static_cast<std::streamoff>(Offset));
			for (std::size_t I = 0; I < Out.size();)
			{
				Check(Limits);
				const auto N = std::min<std::size_t>(65536, Out.size() - I);
				if (!Input.read(reinterpret_cast<char*>(Out.data() + I), N))
				{
					Fail("executable-read", "embedded application is truncated");
				}
				I += N;
			}
			if (ContentSha256(Out) != std::string(Footer.begin() + 32, Footer.begin() + 96))
			{
				Fail("executable-integrity", "embedded application digest differs");
			}
			Error = {};
			return true;
		}
		catch (const FFailure& E)
		{
			Out.clear();
			Error = E.Diagnostic;
			return false;
		}
		catch (const std::exception& E)
		{
			Out.clear();
			Error = {"executable", E.what(), Path, {}};
			return false;
		}
	}
	bool WriteExecutableApplication(const std::string& Launcher, const std::vector<FContentFile>& Files,
	    const std::string& Output, FDiagnostic& Error, const FLimits& Limits)
	{
		fs::path Archive;
		try
		{
			Physical(PathUtil::FromUtf8(Launcher));
			Physical(PathUtil::FromUtf8(Output), true);
			if (fs::exists(PathUtil::FromUtf8(Output)))
			{
				Fail("output-exists", "executable output already exists", Output);
			}
			const auto Stub = ReadFile(PathUtil::FromUtf8(Launcher), Limits);
			if (Stub.size() >= FooterSize && std::equal(Magic.begin(), Magic.end(), Stub.end() - FooterSize))
			{
				Fail("executable-bootstrap", "an application executable cannot be reused as an empty bootstrap");
			}
			std::ifstream Input(PathUtil::FromUtf8(Launcher), std::ios::binary);
			(void)ContentEnd(Input, Stub.size(), true);
			// The temporary ZIP stays beside the new output, on its final volume.
			Archive = PathUtil::MakeTemporarySiblingPath(PathUtil::FromUtf8(Output));
			if (!WriteArchive(Files, PathUtil::ToUtf8(Archive), Error, Limits)) return false;
			auto ArchiveLimits = Limits;
			ArchiveLimits.MaxFileBytes = Limits.MaxArchiveBytes;
			const auto Payload = ReadFile(Archive, ArchiveLimits);
			std::array<std::uint8_t, FooterSize> Footer{};
			std::copy(Magic.begin(), Magic.end(), Footer.begin());
			Put(Footer.data() + 16, Stub.size());
			Put(Footer.data() + 24, Payload.size());
			const auto Hash = ContentSha256(Payload);
			std::copy(Hash.begin(), Hash.end(), Footer.begin() + 32);
			std::vector<std::uint8_t> Combined = Stub;
			Combined.insert(Combined.end(), Payload.begin(), Payload.end());
			Combined.insert(Combined.end(), Footer.begin(), Footer.end());
			WriteFile(PathUtil::FromUtf8(Output), Combined);
			#if !defined(_WIN32)
			fs::permissions(PathUtil::FromUtf8(Output), fs::perms::owner_read | fs::perms::owner_write | fs::perms::owner_exec);
			#endif
			fs::remove(Archive);
			Error = {};
			return true;
		}
		catch (const FFailure& E)
		{
			Error = E.Diagnostic;
		}
		catch (const std::exception& E)
		{
			Error = {"executable-write", E.what(), Output, {}};
		}
			if (!Archive.empty())
		{
			std::error_code Ec;
			fs::remove(Archive, Ec);
		}
		return false;
	}

	bool ValidateExecutableForTarget(const std::string& Path, std::string_view TargetJson,
	    bool RequireSingleFileCompatible, FDiagnostic& Error, const FLimits& Limits)
	{
		try
		{
			Check(Limits);
			const auto Target = Parse(TargetJson, Limits);
			const auto Os = Target.at("os").get<std::string>();
			const auto Arch = Target.at("arch").get<std::string>();
			const auto File = PathUtil::FromUtf8(Path);
			Physical(File);
			if (!fs::is_regular_file(File))
			{
				Fail("launcher-target", "launcher executable must be a regular file", Path);
			}
			std::ifstream Input(File, std::ios::binary | std::ios::ate);
			const auto End = Input ? Input.tellg() : std::streampos{-1};
			if (End < 64)
			{
				Fail("launcher-target", "launcher executable is too small to be a valid native binary", Path);
			}
			const auto Size = static_cast<std::uint64_t>(End);
			const auto ReadAt = [&](std::uint64_t Offset, std::size_t N)
			{
				if (Offset > Size || N > Size - Offset)
				{
					Fail("launcher-target", "launcher executable header is truncated", Path);
				}
				std::vector<std::uint8_t> B(N);
				Input.clear();
				Input.seekg(static_cast<std::streamoff>(Offset));
				if (!Input.read(reinterpret_cast<char*>(B.data()), static_cast<std::streamsize>(N)))
				{
					Fail("launcher-target", "cannot read launcher executable header", Path);
				}
				return B;
			};
			const auto Header = ReadAt(0, 64);
			const auto ReadBE = [](const std::uint8_t* P, unsigned N)
			{
				std::uint64_t V = 0;
				for (unsigned I = 0; I < N; ++I)
				{
					V = (V << 8) | P[I];
				}
				return V;
			};
			const auto HasEmbeddedFooter = [&]()
			{
				if (Size < FooterSize) return false;
				const auto Tail = ReadAt(Size - FooterSize, FooterSize);
				return std::equal(Magic.begin(), Magic.end(), Tail.begin());
			};
			if (Os == "windows")
			{
				if (Header[0] != 'M' || Header[1] != 'Z')
				{
					Fail("launcher-target", "Windows target requires a PE launcher executable", Path);
				}
				const auto PE = Number(Header.data() + 60, 4);
				const auto FileHeader = ReadAt(PE, 24);
				if (std::memcmp(FileHeader.data(), "PE\0\0", 4) != 0)
				{
					Fail("launcher-target", "invalid PE launcher signature", Path);
				}
				const auto Machine = Number(FileHeader.data() + 4, 2);
				bool ArchMatches = false;
				if (Arch == "x86_64") ArchMatches = (Machine == 0x8664);
				else if (Arch == "x86") ArchMatches = (Machine == 0x014c);
				else if (Arch == "arm64") ArchMatches = (Machine == 0xaa64);
				else if (Arch == "arm") ArchMatches = (Machine == 0x01c0 || Machine == 0x01c4);
				else ArchMatches = true;
				if (!ArchMatches)
				{
					Fail("launcher-target", "PE launcher architecture does not match target " + Arch, Path);
				}
				if (RequireSingleFileCompatible)
				{
					if (HasEmbeddedFooter())
					{
						Fail("executable-bootstrap", "an application executable cannot be reused as an empty bootstrap", Path);
					}
					(void)ContentEnd(Input, Size, true);
				}
			}
			else if (Os == "linux")
			{
				if (Header[0] != 0x7f || Header[1] != 'E' || Header[2] != 'L' || Header[3] != 'F')
				{
					Fail("launcher-target", "Linux target requires an ELF launcher executable", Path);
				}
				if ((Header[4] != 1 && Header[4] != 2) || (Header[5] != 1 && Header[5] != 2) || Header[6] != 1)
				{
					Fail("launcher-target", "invalid ELF launcher header", Path);
				}
				const bool Wide = Header[4] == 2;
				const bool Little = Header[5] == 1;
				const auto Machine = Little ? Number(Header.data() + 18, 2) : ReadBE(Header.data() + 18, 2);
				bool ArchMatches = false;
				if (Arch == "x86_64") ArchMatches = Wide && (Machine == 62);
				else if (Arch == "x86") ArchMatches = !Wide && (Machine == 3);
				else if (Arch == "arm64") ArchMatches = Wide && (Machine == 183);
				else if (Arch == "arm") ArchMatches = !Wide && (Machine == 40);
				else if (Arch == "riscv64") ArchMatches = Wide && (Machine == 243);
				else ArchMatches = true;
				if (!ArchMatches)
				{
					Fail("launcher-target", "ELF launcher architecture does not match target " + Arch, Path);
				}
				if (RequireSingleFileCompatible)
				{
					if (HasEmbeddedFooter())
					{
						Fail("executable-bootstrap", "an application executable cannot be reused as an empty bootstrap", Path);
					}
					(void)ContentEnd(Input, Size, true);
				}
			}
			else if (Os == "macos")
			{
				if (RequireSingleFileCompatible)
				{
					Fail("executable-platform", "this envelope provider supports PE and ELF bootstraps; use macos-app, directory or zip for macOS", Path);
				}
				const auto MagicLE = Number(Header.data(), 4);
				const auto MagicBE = ReadBE(Header.data(), 4);
				const auto ExpectedCpu = [&](std::uint64_t Cpu)
				{
					if (Arch == "x86_64") return Cpu == 0x01000007ull;
					if (Arch == "arm64") return Cpu == 0x0100000cull;
					if (Arch == "x86") return Cpu == 7ull;
					if (Arch == "arm") return Cpu == 12ull;
					return true;
				};
				if (MagicLE == 0xfeedfaceull || MagicLE == 0xfeedfacfull)
				{
					const auto Cpu = Number(Header.data() + 4, 4);
					if (!ExpectedCpu(Cpu))
					{
						Fail("launcher-target", "Mach-O launcher architecture does not match target " + Arch, Path);
					}
				}
				else if (MagicBE == 0xfeedfaceull || MagicBE == 0xfeedfacfull)
				{
					const auto Cpu = ReadBE(Header.data() + 4, 4);
					if (!ExpectedCpu(Cpu))
					{
						Fail("launcher-target", "Mach-O launcher architecture does not match target " + Arch, Path);
					}
				}
				else if (MagicBE == 0xcafebabeull || MagicBE == 0xcafebabfull)
				{
					const bool Fat64 = MagicBE == 0xcafebabfull;
					const auto ArchCount = ReadBE(Header.data() + 4, 4);
					if (ArchCount == 0 || ArchCount > 16)
					{
						Fail("launcher-target", "invalid Mach-O universal binary header", Path);
					}
					const std::size_t EntrySize = Fat64 ? 32u : 20u;
					const auto Table = ReadAt(8, static_cast<std::size_t>(ArchCount) * EntrySize);
					bool Matched = false;
					for (std::uint64_t I = 0; I < ArchCount; ++I)
					{
						const auto Cpu = ReadBE(Table.data() + I * EntrySize, 4);
						if (ExpectedCpu(Cpu))
						{
							Matched = true;
							break;
						}
					}
					if (!Matched)
					{
						Fail("launcher-target", "Mach-O universal launcher does not contain target " + Arch, Path);
					}
				}
				else
				{
					Fail("launcher-target", "macOS target requires a Mach-O launcher executable", Path);
				}
			}
			else
			{
				Fail("executable-platform", "unsupported native launcher target platform: " + Os, Path);
			}
			Error = {};
			return true;
		}
		catch (const FFailure& E)
		{
			Error = E.Diagnostic;
			return false;
		}
		catch (const std::exception& E)
		{
			Error = {"launcher-target", E.what(), Path, {}};
			return false;
		}
	}
}
