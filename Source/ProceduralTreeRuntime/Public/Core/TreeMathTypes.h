#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#if !defined(PFT_STANDALONE)
#include "CoreMinimal.h"
#define PFT_CORE_API PROCEDURALTREERUNTIME_API
#else
#define PFT_CORE_API
#endif

namespace PFT
{
	inline constexpr float Pi = 3.14159265358979323846f;
	inline constexpr float TwoPi = 6.28318530717958647692f;
	inline constexpr float HalfPi = 1.57079632679489661923f;
	inline constexpr float GoldenAngleDeg = 137.50776405003785f;
	inline constexpr float GoldenAngleRad = 2.39996322972865332223f;
	inline constexpr float Epsilon = 1e-6f;

	inline float DegToRad(float Deg) { return Deg * (Pi / 180.0f); }
	inline float RadToDeg(float Rad) { return Rad * (180.0f / Pi); }
	inline float Clamp(float V, float MinV, float MaxV) { return std::max(MinV, std::min(MaxV, V)); }
	inline float Saturate(float V) { return Clamp(V, 0.0f, 1.0f); }
	inline float Lerp(float A, float B, float T) { return A + (B - A) * T; }
	inline float SmoothStep(float Edge0, float Edge1, float X)
	{
		const float Denom = (Edge1 - Edge0);
		if (std::fabs(Denom) < Epsilon)
		{
			return X >= Edge1 ? 1.0f : 0.0f;
		}
		const float T = Saturate((X - Edge0) / Denom);
		return T * T * (3.0f - 2.0f * T);
	}

	struct Vec2
	{
		float X = 0.0f;
		float Y = 0.0f;

		constexpr Vec2() = default;
		constexpr Vec2(float InX, float InY) : X(InX), Y(InY) {}

		Vec2 operator+(const Vec2& R) const { return {X + R.X, Y + R.Y}; }
		Vec2 operator-(const Vec2& R) const { return {X - R.X, Y - R.Y}; }
		Vec2 operator*(float S) const { return {X * S, Y * S}; }
		Vec2 operator/(float S) const { return {X / S, Y / S}; }
		float LengthSq() const { return X * X + Y * Y; }
		float Length() const { return std::sqrt(LengthSq()); }
	};

	struct Vec3
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Z = 0.0f;

		constexpr Vec3() = default;
		constexpr Vec3(float InX, float InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
		explicit constexpr Vec3(float S) : X(S), Y(S), Z(S) {}

		Vec3 operator+(const Vec3& R) const { return {X + R.X, Y + R.Y, Z + R.Z}; }
		Vec3 operator-(const Vec3& R) const { return {X - R.X, Y - R.Y, Z - R.Z}; }
		Vec3 operator-() const { return {-X, -Y, -Z}; }
		Vec3 operator*(float S) const { return {X * S, Y * S, Z * S}; }
		Vec3 operator/(float S) const { return {X / S, Y / S, Z / S}; }
		Vec3& operator+=(const Vec3& R) { X += R.X; Y += R.Y; Z += R.Z; return *this; }
		Vec3& operator-=(const Vec3& R) { X -= R.X; Y -= R.Y; Z -= R.Z; return *this; }
		Vec3& operator*=(float S) { X *= S; Y *= S; Z *= S; return *this; }

		float LengthSq() const { return X * X + Y * Y + Z * Z; }
		float Length() const { return std::sqrt(LengthSq()); }

		Vec3 Normalized(const Vec3& Fallback = Vec3(0.0f, 0.0f, 1.0f)) const
		{
			const float LenSq = LengthSq();
			if (LenSq > Epsilon * Epsilon)
			{
				const float Inv = 1.0f / std::sqrt(LenSq);
				return {X * Inv, Y * Inv, Z * Inv};
			}
			return Fallback;
		}

		static float Dot(const Vec3& A, const Vec3& B)
		{
			return A.X * B.X + A.Y * B.Y + A.Z * B.Z;
		}

		static Vec3 Cross(const Vec3& A, const Vec3& B)
		{
			return {
				A.Y * B.Z - A.Z * B.Y,
				A.Z * B.X - A.X * B.Z,
				A.X * B.Y - A.Y * B.X
			};
		}

		static Vec3 Lerp(const Vec3& A, const Vec3& B, float T)
		{
			return {
				PFT::Lerp(A.X, B.X, T),
				PFT::Lerp(A.Y, B.Y, T),
				PFT::Lerp(A.Z, B.Z, T)
			};
		}

		static Vec3 Min(const Vec3& A, const Vec3& B)
		{
			return {std::min(A.X, B.X), std::min(A.Y, B.Y), std::min(A.Z, B.Z)};
		}

		static Vec3 Max(const Vec3& A, const Vec3& B)
		{
			return {std::max(A.X, B.X), std::max(A.Y, B.Y), std::max(A.Z, B.Z)};
		}

		bool IsFinite() const
		{
			return std::isfinite(X) && std::isfinite(Y) && std::isfinite(Z);
		}
	};

	inline Vec3 operator*(float S, const Vec3& V) { return V * S; }

	struct Vec4
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Z = 0.0f;
		float W = 1.0f;

		constexpr Vec4() = default;
		constexpr Vec4(float InX, float InY, float InZ, float InW) : X(InX), Y(InY), Z(InZ), W(InW) {}
		constexpr Vec4(const Vec3& V, float InW) : X(V.X), Y(V.Y), Z(V.Z), W(InW) {}
	};

	struct Box3
	{
		Vec3 Min{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
		Vec3 Max{-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};

		void Expand(const Vec3& P)
		{
			Min = Vec3::Min(Min, P);
			Max = Vec3::Max(Max, P);
		}

		void Expand(const Box3& Other)
		{
			if (Other.IsValid())
			{
				Expand(Other.Min);
				Expand(Other.Max);
			}
		}

		bool IsValid() const { return Min.X <= Max.X && Min.Y <= Max.Y && Min.Z <= Max.Z; }
		Vec3 Center() const { return IsValid() ? (Min + Max) * 0.5f : Vec3(0.0f); }
		Vec3 Extent() const { return IsValid() ? (Max - Min) * 0.5f : Vec3(0.0f); }
		float Radius() const { return Extent().Length(); }
	};

	/** Build an orthonormal basis (Right, Forward) perpendicular to unit vector Up */
	inline void BuildOrthonormalBasis(const Vec3& Axis, Vec3& OutT, Vec3& OutB)
	{
		const Vec3 N = Axis.Normalized();
		const Vec3 Ref = (std::fabs(N.Z) < 0.9f) ? Vec3(0.0f, 0.0f, 1.0f) : Vec3(1.0f, 0.0f, 0.0f);
		OutT = Vec3::Cross(Ref, N).Normalized();
		OutB = Vec3::Cross(N, OutT).Normalized();
	}

	/** Rodrigues rotation of V around unit Axis by AngleRad */
	inline Vec3 RotateAroundAxis(const Vec3& V, const Vec3& UnitAxis, float AngleRad)
	{
		const float C = std::cos(AngleRad);
		const float S = std::sin(AngleRad);
		return V * C + Vec3::Cross(UnitAxis, V) * S + UnitAxis * (Vec3::Dot(UnitAxis, V) * (1.0f - C));
	}

	/** Deterministic SplitMix64-backed PRNG for cross-platform identical trees */
	class Rng
	{
	public:
		explicit Rng(uint64_t Seed = 1337ULL) : State(Seed ^ 0x9E3779B97F4A7C15ULL) {}

		uint64_t NextU64()
		{
			uint64_t Z = (State += 0x9E3779B97F4A7C15ULL);
			Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ULL;
			Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBULL;
			return Z ^ (Z >> 31);
		}

		uint32_t NextU32() { return static_cast<uint32_t>(NextU64() >> 32); }

		/** Uniform float in [0, 1) */
		float NextFloat()
		{
			return static_cast<float>(NextU64() >> 40) * (1.0f / 16777216.0f);
		}

		float NextRange(float MinV, float MaxV)
		{
			return Lerp(MinV, MaxV, NextFloat());
		}

		int32_t NextIntRange(int32_t MinInclusive, int32_t MaxInclusive)
		{
			if (MaxInclusive <= MinInclusive)
			{
				return MinInclusive;
			}
			const uint64_t Span = static_cast<uint64_t>(MaxInclusive - MinInclusive) + 1ULL;
			return MinInclusive + static_cast<int32_t>(NextU64() % Span);
		}

		Vec3 NextUnitSphere()
		{
			const float Z = NextRange(-1.0f, 1.0f);
			const float Phi = NextRange(0.0f, TwoPi);
			const float R = std::sqrt(std::max(0.0f, 1.0f - Z * Z));
			return {R * std::cos(Phi), R * std::sin(Phi), Z};
		}

		Rng Fork(uint64_t Salt) const
		{
			return Rng(State ^ (Salt * 0xD1B54A32D192ED03ULL + 0x9E3779B97F4A7C15ULL));
		}

	private:
		uint64_t State;
	};

	/** Deterministic integer hash for smooth 3D gradient/value noise */
	inline float Hash3D(int32_t IX, int32_t IY, int32_t IZ, uint32_t Seed = 0u)
	{
		uint32_t H = static_cast<uint32_t>(IX) * 374761393u
			+ static_cast<uint32_t>(IY) * 668265263u
			+ static_cast<uint32_t>(IZ) * 2147483647u
			+ Seed * 1274126177u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H ^= (H >> 16);
		return static_cast<float>(H & 0x00FFFFFFu) * (1.0f / 16777215.0f) * 2.0f - 1.0f;
	}

	inline float Noise3D(const Vec3& P, uint32_t Seed = 0u)
	{
		const int32_t X0 = static_cast<int32_t>(std::floor(P.X));
		const int32_t Y0 = static_cast<int32_t>(std::floor(P.Y));
		const int32_t Z0 = static_cast<int32_t>(std::floor(P.Z));

		const float FX = P.X - static_cast<float>(X0);
		const float FY = P.Y - static_cast<float>(Y0);
		const float FZ = P.Z - static_cast<float>(Z0);

		const float UX = FX * FX * (3.0f - 2.0f * FX);
		const float UY = FY * FY * (3.0f - 2.0f * FY);
		const float UZ = FZ * FZ * (3.0f - 2.0f * FZ);

		const float C000 = Hash3D(X0, Y0, Z0, Seed);
		const float C100 = Hash3D(X0 + 1, Y0, Z0, Seed);
		const float C010 = Hash3D(X0, Y0 + 1, Z0, Seed);
		const float C110 = Hash3D(X0 + 1, Y0 + 1, Z0, Seed);
		const float C001 = Hash3D(X0, Y0, Z0 + 1, Seed);
		const float C101 = Hash3D(X0 + 1, Y0, Z0 + 1, Seed);
		const float C011 = Hash3D(X0, Y0 + 1, Z0 + 1, Seed);
		const float C111 = Hash3D(X0 + 1, Y0 + 1, Z0 + 1, Seed);

		const float X00 = Lerp(C000, C100, UX);
		const float X10 = Lerp(C010, C110, UX);
		const float X01 = Lerp(C001, C101, UX);
		const float X11 = Lerp(C011, C111, UX);

		const float Y0V = Lerp(X00, X10, UY);
		const float Y1V = Lerp(X01, X11, UY);
		return Lerp(Y0V, Y1V, UZ);
	}

	inline float Fbm3D(const Vec3& P, int32_t Octaves = 3, uint32_t Seed = 0u)
	{
		float Sum = 0.0f;
		float Amp = 0.5f;
		float Freq = 1.0f;
		float Norm = 0.0f;
		for (int32_t i = 0; i < Octaves; ++i)
		{
			Sum += Amp * Noise3D(P * Freq, Seed + static_cast<uint32_t>(i) * 1013u);
			Norm += Amp;
			Amp *= 0.5f;
			Freq *= 2.03f;
		}
		return Norm > Epsilon ? (Sum / Norm) : 0.0f;
	}

	/** 32-sample fast LUT sampled from UE FRichCurve so worker threads never read UObjects */
	struct CurveLUT
	{
		static constexpr int32_t NumSamples = 32;
		std::array<float, NumSamples> Values{};

		CurveLUT()
		{
			FillLinear(1.0f, 1.0f);
		}

		void FillLinear(float StartVal, float EndVal)
		{
			for (int32_t i = 0; i < NumSamples; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(NumSamples - 1);
				Values[static_cast<size_t>(i)] = Lerp(StartVal, EndVal, T);
			}
		}

		float Sample(float T) const
		{
			const float Clamped = Saturate(T) * static_cast<float>(NumSamples - 1);
			const int32_t Idx0 = std::min(NumSamples - 1, static_cast<int32_t>(std::floor(Clamped)));
			const int32_t Idx1 = std::min(NumSamples - 1, Idx0 + 1);
			const float Frac = Clamped - static_cast<float>(Idx0);
			return Lerp(Values[static_cast<size_t>(Idx0)], Values[static_cast<size_t>(Idx1)], Frac);
		}
	};

#if !defined(PFT_STANDALONE)
	inline FVector ToFVector(const Vec3& V) { return FVector(V.X, V.Y, V.Z); }
	inline FVector3f ToFVector3f(const Vec3& V) { return FVector3f(V.X, V.Y, V.Z); }
	inline FVector2f ToFVector2f(const Vec2& V) { return FVector2f(V.X, V.Y); }
	inline FVector4f ToFVector4f(const Vec4& V) { return FVector4f(V.X, V.Y, V.Z, V.W); }
	inline Vec3 FromFVector(const FVector& V) { return Vec3(static_cast<float>(V.X), static_cast<float>(V.Y), static_cast<float>(V.Z)); }
#endif
} // namespace PFT
