/**
 ** Supermodel
 ** A Sega Model Series Arcade Emulator.
 **
 ** This file is part of Supermodel.
 **
 ** Supermodel is free software: you can redistribute it and/or modify it under
 ** the terms of the GNU General Public License as published by the Free
 ** Software Foundation, either version 3 of the License, or (at your option)
 ** any later version.
 **
 ** Supermodel is distributed in the hope that it will be useful, but WITHOUT
 ** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 ** FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 ** more details.
 **
 ** You should have received a copy of the GNU General Public License along
 ** with Supermodel.  If not, see <http://www.gnu.org/licenses/>.
 **/

/*
 * SHARCFast.inl (part of SHARC.cpp)
 *
 * The interpreter's fast path, for consoles. MAME's handlers in SHARC.cpp stay
 * the reference: this does what they do for the common instructions, and
 * hands everything else to them.
 *
 * - Program words are decoded once and kept (CSHARC::FastOp) until one of them
 *   is written.
 * - Only straight pipelines are run here: fetch, decode and execute one after
 *   the other in memory (jumps, their delay slots and loops are followed).
 * - Handlers touch internal RAM, and the bus if it is a plain one
 *   (SetPlainBus()). An access to anything else returns SLOW before anything
 *   has changed, and MAME's handler runs the instruction.
 * - Floating point: the host computes with its rounding set to the SHARC's and
 *   denormals taken as zeros, as the SHARC does. Its results tell when one of
 *   the numbers was a NaN or an infinity, or when the result over- or
 *   underflows: MAME's code does those again.
 * - A loop that comes back to the same place with the same registers, without
 *   having written or read anything outside, goes on for the rest of the
 *   slice: nothing it looks at can change before that. It is skipped. This is
 *   how the games wait for the i960's next command.
 */

namespace
{
	// The host's floating point mode: denormals are zeros, and rounding is to
	// nearest or towards zero
#if defined(__aarch64__)
	constexpr bool HOST_FLOAT = true;
	typedef uint64_t HostFloatMode;
	inline HostFloatMode GetHostFloatMode() { uint64_t m; __asm__ __volatile__("mrs %0, fpcr" : "=r"(m) : : "memory"); return m; }
	inline void SetHostFloatMode(HostFloatMode m) { __asm__ __volatile__("msr fpcr, %0" : : "r"(m) : "memory"); }
	inline HostFloatMode SHARCFloatMode(bool truncate) { return (uint64_t(1) << 24) | (truncate ? uint64_t(3) << 22 : 0); }
	constexpr HostFloatMode HOST_FLOAT_DEFAULT = 0;
#elif defined(__SSE2__) && defined(__GNUC__)
	constexpr bool HOST_FLOAT = true;
	typedef uint32_t HostFloatMode;
	inline HostFloatMode GetHostFloatMode() { uint32_t m; __asm__ __volatile__("stmxcsr %0" : "=m"(m) : : "memory"); return m; }
	inline void SetHostFloatMode(HostFloatMode m) { __asm__ __volatile__("ldmxcsr %0" : : "m"(m) : "memory"); }
	inline HostFloatMode SHARCFloatMode(bool truncate) { return 0x9fc0u | (truncate ? 0x6000u : 0); }
	constexpr HostFloatMode HOST_FLOAT_DEFAULT = 0x1f80u;
#else
	constexpr bool HOST_FLOAT = false;
	typedef uint32_t HostFloatMode;
	inline HostFloatMode GetHostFloatMode() { return 0; }
	inline void SetHostFloatMode(HostFloatMode) {}
	inline HostFloatMode SHARCFloatMode(bool) { return 0; }
	constexpr HostFloatMode HOST_FLOAT_DEFAULT = 0;
#endif
}

struct SHARCFast
{
	typedef CSHARC C;
	typedef CSHARC::FastOp Op;

	enum
	{
		DONE,           // the instruction has run
		SLOW,           // nothing has happened yet: MAME's handler has to run it
		ACCESSED,       // has run, with an access to the bus: it may have ended the slice
		JUMP,           // has run: go to m_fastTarget
		JUMP_DELAYED,   // has run: go there after two more instructions
		LOOP            // has run: the loop registers have changed
	};

	// The groups of compute operations with their own code
	enum { NONE, FMUL, FADD, FSUB, FMUL_FADD, FMUL_FSUB, FMUL_DUAL, OTHER, COMPUTES };

	static constexpr uint64_t OPCODE = 0x0000ffffffffffffULL;
	static constexpr uint64_t PLAIN = 1ULL << 63;     // in FastOp::opcode: decoded, and does not jump
	static constexpr uint32_t ALU_FLAGS = C::AZ | C::AN | C::AV | C::AC | C::AS | C::AI;
	static constexpr uint32_t MUL_FLAGS = C::MN | C::MV | C::MU | C::MI;

	/* Memory: the two blocks as one array of 0x10000 words. The second one is
	   there three times, from 28000, 30000 and 38000. The games use 30000. */

	static inline bool DmFast(uint32_t a) { return a - 0x20000u < 0x20000u; }
	static inline uint32_t DmWord(uint32_t a) { return (a & 0x7fff) | ((a | (a >> 1)) & 0x8000); }
	static inline uint32_t DmWordOrNone(uint32_t a) { return DmFast(a) ? DmWord(a) : 0x10000u; }
	static inline uint32_t *Memory(C &c) { return reinterpret_cast<uint32_t *>(c.m_blocks); }
	static inline uint32_t Read(C &c, uint32_t w) { return Memory(c)[w]; }

	// The word that holds the upper 32 bits of a program word: from 0x10000 up,
	// none here
	static inline uint32_t PmWord(uint32_t a)
	{
		static const uint32_t page[32] =
		{
			0x0000, 0x2000, 0x3000, 0x5000, 0x6000, 0x10000, 0x10000, 0x10000,
			0x8000, 0xa000, 0xb000, 0xd000, 0xe000, 0x10000, 0x10000, 0x10000,
			0x8000, 0xa000, 0xb000, 0xd000, 0xe000, 0x10000, 0x10000, 0x10000,
			0x8000, 0xa000, 0xb000, 0xd000, 0xe000, 0x10000, 0x10000, 0x10000
		};
		uint32_t const o = a - 0x20000u;
		if (o >= 0x20000u)
			return 0x10000u;
		return page[o >> 12] + (o & 0xfff);
	}
	static inline bool PmFast(uint32_t w) { return w < 0x10000u; }

	static inline void Write(C &c, uint32_t w, uint32_t v)
	{
		Memory(c)[w] = v;
		c.m_fastTouched = true;
		if (c.m_fastCode[w >> 6])
			c.FastInvalidate(w);
	}

	// Data addresses outside, on a plain bus
	static inline bool External(C &c, uint32_t a) { return a >= 0x80000 && c.m_plainBus; }

	static inline uint32_t ReadAny(C &c, uint32_t a)
	{
		if (DmFast(a))
			return Read(c, DmWord(a));
		c.m_fastTouched = true;
		return c.m_bus->ReadData(a);
	}

	static inline void WriteAny(C &c, uint32_t a, uint32_t v)
	{
		if (DmFast(a))
			Write(c, DmWord(a), v);
		else
		{
			c.m_fastTouched = true;
			c.m_bus->WriteData(a, v);
		}
	}

	/* Registers */

	static inline __attribute__((always_inline)) void UpdateI(C::sharc_internal_state::SHARC_DAG &dag, int i, uint32_t m)
	{
		uint32_t v = dag.i[i] + m;
		uint32_t const l = dag.l[i];
		if (l != 0)
		{
			if (v >= dag.b[i] + l)
				v -= l;
			else if (v < dag.b[i])
				v += l;
		}
		dag.i[i] = v;
	}

	static inline uint32_t GetReg(C &c, unsigned ureg)
	{
		return ureg < 0x10 ? uint32_t(c.m_core_state.r[ureg].r) : c.GET_UREG(int(ureg));
	}

	static inline void SetReg(C &c, unsigned ureg, uint32_t v)
	{
		if (ureg < 0x10)
			c.m_core_state.r[ureg].r = int32_t(v);
		else
			c.SET_UREG(int(ureg), v);
	}

	// Writing MODE2, MODE1 and IMASK does more than that
	static bool PlainWrite(unsigned ureg) { return ureg < 0x7a || ureg == 0x7c || ureg > 0x7d; }

	/* Floating point */

	// MAME's code expects the host's usual mode
	struct UsualFloat
	{
		HostFloatMode const m_mode;
		UsualFloat() : m_mode(GetHostFloatMode()) { SetHostFloatMode(HOST_FLOAT_DEFAULT); }
		~UsualFloat() { SetHostFloatMode(m_mode); }
	};

	template <int K> static __attribute__((noinline)) void SlowFloat(C &c, uint32_t w)
	{
		UsualFloat usual;
		int const rn = (w >> 8) & 0xf, rx = (w >> 4) & 0xf, ry = w & 0xf;
		int const fm = (w >> 12) & 0xf, fa = rn, fxm = (w >> 6) & 3, fym = ((w >> 4) & 3) + 4, fxa = ((w >> 2) & 3) + 8, fya = (w & 3) + 12;
		switch (K)
		{
		case FMUL:      c.compute_fmul(rn, rx, ry); break;
		case FADD:      c.compute_fadd(rn, rx, ry); break;
		case FSUB:      c.compute_fsub(rn, rx, ry); break;
		case FMUL_FADD: c.compute_fmul_fadd(fm, fxm, fym, fa, fxa, fya); break;
		case FMUL_FSUB: c.compute_fmul_fsub(fm, fxm, fym, fa, fxa, fya); break;
		case FMUL_DUAL: c.compute_fmul_dual_fadd_fsub(fm, fxm, fym, fa, (w >> 16) & 0xf, fxa, fya); break;
		default:        c.COMPUTE(w & 0x7fffff); break;
		}
	}

	static inline uint32_t Bits(float f) { uint32_t v; memcpy(&v, &f, 4); return v; }

	// A result that needs no second look: not zero (it may be an underflow), and
	// not an infinity or a NaN. An infinity or a NaN among the operands would
	// have given one. The largest number is left out too: when truncating, an
	// overflow ends there.
	static inline bool Good(uint32_t v) { return (v << 1) - 1u < 0xfefffffdu; }

	// A zero, or a number that is not a denormal, an infinity or a NaN
	static inline bool Ordinary(uint32_t v)
	{
		uint32_t const t = v << 1;
		return (t - 0x01000000u < 0xfdfffffeu) | (t == 0);
	}
	static inline uint32_t AluFlags(uint32_t v) { return ((v >> 29) & C::AN) | uint32_t((v << 1) == 0); }
	static inline uint32_t MulFlags(uint32_t v) { return (v >> 25) & C::MN; }

	// The second look: zeros that are exact
	static bool ExactProduct(C::SHARC_REG x, C::SHARC_REG y, uint32_t r) { return Good(r) || (Ordinary(x.r) && Ordinary(y.r) && (r << 1) == 0 && (x.f == 0.0f || y.f == 0.0f)); }
	static bool ExactSum(C::SHARC_REG x, C::SHARC_REG y, uint32_t r) { return Good(r) || (Ordinary(x.r) && Ordinary(y.r) && (r << 1) == 0 && x.f == -y.f); }
	static bool ExactDifference(C::SHARC_REG x, C::SHARC_REG y, uint32_t r) { return Good(r) || (Ordinary(x.r) && Ordinary(y.r) && (r << 1) == 0 && x.f == y.f); }

	template <int K> static __attribute__((noinline)) void SecondLook(C &c, uint32_t w)
	{
		C::sharc_internal_state &s = c.m_core_state;
		if (K == FMUL || K == FADD || K == FSUB)
		{
			C::SHARC_REG const x = s.r[(w >> 4) & 0xf], y = s.r[w & 0xf];
			uint32_t const r = Bits(K == FMUL ? x.f * y.f : K == FADD ? x.f + y.f : x.f - y.f);
			if (K == FMUL ? ExactProduct(x, y, r) : K == FADD ? ExactSum(x, y, r) : ExactDifference(x, y, r))
			{
				s.r[(w >> 8) & 0xf].r = int32_t(r);
				if (K == FMUL)
					s.astat = (s.astat & ~MUL_FLAGS) | MulFlags(r);
				else
					s.astat = (s.astat & ~ALU_FLAGS) | C::AF | AluFlags(r);
				return;
			}
		}
		else
		{
			C::SHARC_REG const xm = s.r[(w >> 6) & 3], ym = s.r[((w >> 4) & 3) + 4];
			C::SHARC_REG const xa = s.r[((w >> 2) & 3) + 8], ya = s.r[(w & 3) + 12];
			uint32_t const m = Bits(xm.f * ym.f), a = Bits(K == FMUL_FSUB ? xa.f - ya.f : xa.f + ya.f), d = Bits(xa.f - ya.f);
			if (ExactProduct(xm, ym, m) && (K == FMUL_FSUB ? ExactDifference(xa, ya, a) : ExactSum(xa, ya, a)) &&
				(K != FMUL_DUAL || ExactDifference(xa, ya, d)))
			{
				uint32_t flags = C::AF | MulFlags(m) | AluFlags(a);
				s.r[(w >> 12) & 0xf].r = int32_t(m);
				s.r[(w >> 8) & 0xf].r = int32_t(a);
				if (K == FMUL_DUAL)
				{
					flags |= AluFlags(d);
					s.r[(w >> 16) & 0xf].r = int32_t(d);
				}
				s.astat = (s.astat & ~(ALU_FLAGS | MUL_FLAGS)) | flags;
				return;
			}
		}
		SlowFloat<K>(c, w);
	}

	template <int K> static inline __attribute__((always_inline)) void Compute(C &c, const Op &op)
	{
		C::sharc_internal_state &s = c.m_core_state;
		uint32_t const w = uint32_t(op.opcode);
		if (K == NONE)
			return;
		if (K == OTHER)
		{
			op.compute(c, w);
			return;
		}
		if (K == FMUL || K == FADD || K == FSUB)
		{
			C::SHARC_REG const x = s.r[(w >> 4) & 0xf], y = s.r[w & 0xf];
			uint32_t const r = Bits(K == FMUL ? x.f * y.f : K == FADD ? x.f + y.f : x.f - y.f);
			if (__builtin_expect(Good(r), 1))
			{
				s.r[(w >> 8) & 0xf].r = int32_t(r);
				if (K == FMUL)
					s.astat = (s.astat & ~MUL_FLAGS) | MulFlags(r);
				else
					s.astat = (s.astat & ~ALU_FLAGS) | C::AF | ((r >> 29) & C::AN);
				return;
			}
		}
		else
		{
			C::SHARC_REG const xm = s.r[(w >> 6) & 3], ym = s.r[((w >> 4) & 3) + 4];
			C::SHARC_REG const xa = s.r[((w >> 2) & 3) + 8], ya = s.r[(w & 3) + 12];
			uint32_t const m = Bits(xm.f * ym.f);
			uint32_t const a = Bits(K == FMUL_FSUB ? xa.f - ya.f : xa.f + ya.f);
			uint32_t const d = K == FMUL_DUAL ? Bits(xa.f - ya.f) : 1u;
			if (__builtin_expect(Good(m) & Good(a) & Good(d), 1))
			{
				uint32_t negative = a;
				s.r[(w >> 12) & 0xf].r = int32_t(m);
				s.r[(w >> 8) & 0xf].r = int32_t(a);
				if (K == FMUL_DUAL)
				{
					negative |= d;
					s.r[(w >> 16) & 0xf].r = int32_t(d);
				}
				s.astat = (s.astat & ~(ALU_FLAGS | MUL_FLAGS)) | C::AF | MulFlags(m) | ((negative >> 29) & C::AN);
				return;
			}
		}
		SecondLook<K>(c, w);
	}

	/* The other compute operations: MAME's */

	template <void (CSHARC::*F)(int, int, int)> static void Compute3(C &c, uint32_t w) { (c.*F)((w >> 8) & 0xf, (w >> 4) & 0xf, w & 0xf); }
	template <void (CSHARC::*F)(int, int)> static void Compute2(C &c, uint32_t w) { (c.*F)((w >> 8) & 0xf, (w >> 4) & 0xf); }
	template <void (CSHARC::*F)(int, int)> static void Compare(C &c, uint32_t w) { (c.*F)((w >> 4) & 0xf, w & 0xf); }
	static void ComputeAny(C &c, uint32_t w) { c.COMPUTE(w & 0x7fffff); }
	// The ones that look at their operands as the host's numbers
	template <void (CSHARC::*F)(int, int, int)> static void Float3(C &c, uint32_t w)
	{
		if (Ordinary(uint32_t(c.m_core_state.r[(w >> 4) & 0xf].r)) && Ordinary(uint32_t(c.m_core_state.r[w & 0xf].r)))
			Compute3<F>(c, w);
		else
			SlowFloat<OTHER>(c, w);
	}
	template <void (CSHARC::*F)(int, int)> static void Float2(C &c, uint32_t w)
	{
		if (Ordinary(uint32_t(c.m_core_state.r[(w >> 4) & 0xf].r)))
			Compute2<F>(c, w);
		else
			SlowFloat<OTHER>(c, w);
	}
	static void FloatCompare(C &c, uint32_t w)
	{
		C::SHARC_REG const x = c.m_core_state.r[(w >> 4) & 0xf], y = c.m_core_state.r[w & 0xf];
		if (Ordinary(uint32_t(x.r)) && Ordinary(uint32_t(y.r)))
			c.compute_fcomp((w >> 4) & 0xf, w & 0xf);
		else
			SlowFloat<OTHER>(c, w);
	}
	static void DualFloat(C &c, uint32_t w)     // Fa = Fx + Fy, Fs = Fx - Fy
	{
		C::sharc_internal_state &s = c.m_core_state;
		C::SHARC_REG const x = s.r[(w >> 4) & 0xf], y = s.r[w & 0xf];
		uint32_t const a = Bits(x.f + y.f), d = Bits(x.f - y.f);
		if (ExactSum(x, y, a) && ExactDifference(x, y, d))
		{
			s.r[(w >> 8) & 0xf].r = int32_t(a);
			s.r[(w >> 12) & 0xf].r = int32_t(d);
			s.astat = (s.astat & ~ALU_FLAGS) | C::AF | AluFlags(a) | AluFlags(d);
			return;
		}
		SlowFloat<OTHER>(c, w);
	}

	static int Classify(uint32_t w, C::ComputeFn &fn)
	{
		w &= 0x7fffff;
		fn = &ComputeAny;
		if (w == 0)
			return NONE;
		if (w & 0x400000)
		{
			unsigned const multi = (w >> 16) & 0x3f;
			fn = &SlowFloat<OTHER>;
			if (HOST_FLOAT)
			{
				if (multi == 0x18) return FMUL_FADD;
				if (multi == 0x19) return FMUL_FSUB;
				if (multi >= 0x30) return FMUL_DUAL;
			}
			return OTHER;
		}
		unsigned const unit = (w >> 20) & 3, op = (w >> 12) & 0xff;
		if (unit == 1 && op == 0x30)
		{
			fn = &SlowFloat<OTHER>;
			return HOST_FLOAT ? FMUL : OTHER;
		}
		if (unit != 0)
			return OTHER;
		if (op >= 0xf0)
		{
			fn = HOST_FLOAT ? &DualFloat : &SlowFloat<OTHER>;
			return OTHER;
		}
		switch (op)
		{
		case 0x81: fn = &SlowFloat<OTHER>; return HOST_FLOAT ? FADD : OTHER;
		case 0x82: fn = &SlowFloat<OTHER>; return HOST_FLOAT ? FSUB : OTHER;
		case 0x89: case 0x91: case 0x92: case 0xda: case 0xe3: fn = &SlowFloat<OTHER>; break;
		case 0x01: fn = &Compute3<&C::compute_add>; break;
		case 0x02: fn = &Compute3<&C::compute_sub>; break;
		case 0x0a: fn = &Compare<&C::compute_comp>; break;
		case 0x21: fn = &Compute2<&C::compute_pass>; break;
		case 0x22: fn = &Compute2<&C::compute_neg>; break;
		case 0x29: fn = &Compute2<&C::compute_inc>; break;
		case 0x2a: fn = &Compute2<&C::compute_dec>; break;
		case 0x30: fn = &Compute2<&C::compute_abs>; break;
		case 0x40: fn = &Compute3<&C::compute_and>; break;
		case 0x41: fn = &Compute3<&C::compute_or>; break;
		case 0x42: fn = &Compute3<&C::compute_xor>; break;
		case 0x8a: fn = &FloatCompare; break;
		case 0xa1: fn = &Compute2<&C::compute_fpass>; break;
		case 0xa2: fn = &Compute2<&C::compute_fneg>; break;
		case 0xb0: fn = &Compute2<&C::compute_fabs>; break;
		case 0xc4: fn = &Compute2<&C::compute_recips>; break;
		case 0xc5: fn = &Compute2<&C::compute_rsqrts>; break;
		case 0xc9: fn = &Float2<&C::compute_fix>; break;
		case 0xca: fn = &Compute2<&C::compute_float>; break;
		case 0xd9: fn = &Compute3<&C::compute_fix_scaled>; break;
		case 0xe1: fn = &Float3<&C::compute_fmin>; break;
		case 0xe2: fn = &Float3<&C::compute_fmax>; break;
		default:   break;
		}
		return OTHER;
	}

	/* Instructions. As in MAME's handlers: a register that is stored is read
	   before the computation, one that is loaded is written after it. */

	static int Slow(C &, const Op &) { return SLOW; }
	static int Nop(C &, const Op &) { return DONE; }

	static int Conditional(C &c, const Op &op)
	{
		return c.IF_CONDITION_CODE(int(op_get_cond(op.opcode))) ? op.body(c, op) : int(DONE);
	}

	// compute, dreg <-> DM, dreg <-> PM
	template <int K, int PMD, int DMD, int EXT = 0> static int Dual(C &c, const Op &op)
	{
		C::sharc_internal_state &s = c.m_core_state;
		uint64_t const w = op.opcode;
		unsigned const pmi = op_get_pmi(w), dmi = op_get_dmi(w);
		uint32_t const pw = PmWord(s.dag2.i[pmi]), da = s.dag1.i[dmi];
		if (!PmFast(pw) || (EXT ? !External(c, da) : !DmFast(da)))
			return EXT ? int(SLOW) : Dual<K, PMD, DMD, 1>(c, op);
		C::SHARC_REG &pr = s.r[(w >> 23) & 0xf], &dr = s.r[(w >> 33) & 0xf];
		uint32_t const pv = uint32_t(pr.r), dv = uint32_t(dr.r);
		Compute<K>(c, op);
		if (PMD) Write(c, pw, pv); else pr.r = int32_t(Read(c, pw));
		UpdateI(s.dag2, int(pmi), s.dag2.m[op_get_pmm(w)]);
		if (EXT)
		{
			if (DMD) WriteAny(c, da, dv); else dr.r = int32_t(ReadAny(c, da));
		}
		else if (DMD) Write(c, DmWord(da), dv); else dr.r = int32_t(Read(c, DmWord(da)));
		UpdateI(s.dag1, int(dmi), s.dag1.m[op_get_dmm(w)]);
		return EXT ? int(ACCESSED) : int(DONE);
	}

	template <int K> static int ComputeOnly(C &c, const Op &op)
	{
		Compute<K>(c, op);
		return DONE;
	}

	// compute, ureg <-> DM or PM, address modified before (not kept) or after
	template <int K, int PM, int STORE, int POST, int EXT = 0> static int Ureg(C &c, const Op &op)
	{
		C::sharc_internal_state &s = c.m_core_state;
		uint64_t const w = op.opcode;
		unsigned const i = (w >> 41) & 7, m = (w >> 38) & 7, ureg = (w >> 23) & 0xff;
		C::sharc_internal_state::SHARC_DAG &dag = PM ? s.dag2 : s.dag1;
		uint32_t const a = POST ? dag.i[i] : dag.i[i] + dag.m[m];
		uint32_t const word = PM ? PmWord(a) : DmWordOrNone(a);
		if (EXT ? !External(c, a) : word >= 0x10000u)
			return EXT || PM ? int(SLOW) : Ureg<K, PM, STORE, POST, !PM>(c, op);
		uint32_t const v = STORE ? GetReg(c, ureg) : 0;
		Compute<K>(c, op);
		if (EXT)
		{
			if (STORE) WriteAny(c, a, v); else SetReg(c, ureg, ReadAny(c, a));
		}
		else if (STORE) Write(c, word, v); else SetReg(c, ureg, Read(c, word));
		if (POST)
			UpdateI(dag, int(i), dag.m[m]);
		return EXT ? int(ACCESSED) : int(DONE);
	}

	// compute, dreg <-> DM or PM, address modified by a number
	template <int K, int PM, int STORE, int POST, int EXT = 0> static int Dreg(C &c, const Op &op)
	{
		C::sharc_internal_state &s = c.m_core_state;
		uint64_t const w = op.opcode;
		unsigned const i = (w >> 41) & 7;
		uint32_t const mod = uint32_t(op_get_reladdr(w));
		C::sharc_internal_state::SHARC_DAG &dag = PM ? s.dag2 : s.dag1;
		uint32_t const a = POST ? dag.i[i] : dag.i[i] + mod;
		uint32_t const word = PM ? PmWord(a) : DmWordOrNone(a);
		if (EXT ? !External(c, a) : word >= 0x10000u)
			return EXT || PM ? int(SLOW) : Dreg<K, PM, STORE, POST, !PM>(c, op);
		C::SHARC_REG &r = s.r[(w >> 23) & 0xf];
		uint32_t const v = uint32_t(r.r);
		Compute<K>(c, op);
		if (EXT)
		{
			if (STORE) WriteAny(c, a, v); else r.r = int32_t(ReadAny(c, a));
		}
		else if (STORE) Write(c, word, v); else r.r = int32_t(Read(c, word));
		if (POST)
			UpdateI(dag, int(i), mod);
		return EXT ? int(ACCESSED) : int(DONE);
	}

	template <int K> static int UregToUreg(C &c, const Op &op)
	{
		uint32_t const v = GetReg(c, op_get_ureg_src(op.opcode));
		Compute<K>(c, op);
		SetReg(c, op_get_ureg_dst(op.opcode), v);
		return DONE;
	}
	template <int K> static int UregToUregIf(C &c, const Op &op)    // its condition is elsewhere
	{
		return c.IF_CONDITION_CODE(int(op_get_cond_ureg(op.opcode))) ? UregToUreg<K>(c, op) : int(DONE);
	}

	static inline void Shift(C &c, uint64_t w)
	{
		c.SHIFT_OPERATION_IMM(int(w >> 16) & 0x3f, int(((w >> 8) & 0xff) | ((w >> 19) & 0xf00)), int(w >> 4) & 0xf, int(w & 0xf));
	}

	static int ShiftOnly(C &c, const Op &op)
	{
		Shift(c, op.opcode);
		return DONE;
	}

	template <int PM, int STORE> static int ShiftDreg(C &c, const Op &op)
	{
		C::sharc_internal_state &s = c.m_core_state;
		uint64_t const w = op.opcode;
		unsigned const i = (w >> 41) & 7, m = (w >> 38) & 7;
		C::sharc_internal_state::SHARC_DAG &dag = PM ? s.dag2 : s.dag1;
		uint32_t const word = PM ? PmWord(dag.i[i]) : DmWordOrNone(dag.i[i]);
		if (word >= 0x10000u)
			return SLOW;
		C::SHARC_REG &r = s.r[(w >> 23) & 0xf];
		uint32_t const v = uint32_t(r.r);
		Shift(c, w);
		if (STORE) Write(c, word, v); else r.r = int32_t(Read(c, word));
		UpdateI(dag, int(i), dag.m[m]);
		return DONE;
	}

	template <int K, int PM> static int ComputeModify(C &c, const Op &op)
	{
		uint64_t const w = op.opcode;
		C::sharc_internal_state::SHARC_DAG &dag = PM ? c.m_core_state.dag2 : c.m_core_state.dag1;
		Compute<K>(c, op);
		UpdateI(dag, int((w >> 30) & 7), dag.m[(w >> 27) & 7]);
		return DONE;
	}

	template <int PM> static int Modify(C &c, const Op &op)
	{
		C::sharc_internal_state::SHARC_DAG &dag = PM ? c.m_core_state.dag2 : c.m_core_state.dag1;
		UpdateI(dag, int((op.opcode >> 32) & 7), uint32_t(op.opcode));
		return DONE;
	}

	// ureg <-> DM or PM, at an address, or at a distance from an I register
	template <int PM, int STORE, int INDIRECT> static int UregAt(C &c, const Op &op)
	{
		uint64_t const w = op.opcode;
		uint32_t a = uint32_t(w);
		if (INDIRECT)
		{
			if (PM && !STORE)
				a &= 0xffffff;
			a += (PM ? c.m_core_state.dag2 : c.m_core_state.dag1).i[(w >> 41) & 7];
		}
		uint32_t const word = PM ? PmWord(a) : DmWordOrNone(a);
		unsigned const ureg = (w >> 32) & 0xff;
		if (word >= 0x10000u)
		{
			if (PM || !External(c, a))
				return SLOW;
			if (STORE) WriteAny(c, a, GetReg(c, ureg)); else SetReg(c, ureg, ReadAny(c, a));
			return ACCESSED;
		}
		if (STORE) Write(c, word, GetReg(c, ureg)); else SetReg(c, ureg, Read(c, word));
		return DONE;
	}

	template <int PM> static int ImmediateToMemory(C &c, const Op &op)
	{
		uint64_t const w = op.opcode;
		unsigned const i = (w >> 41) & 7, m = (w >> 38) & 7;
		C::sharc_internal_state::SHARC_DAG &dag = PM ? c.m_core_state.dag2 : c.m_core_state.dag1;
		uint32_t const word = PM ? PmWord(dag.i[i]) : DmWordOrNone(dag.i[i]);
		if (word >= 0x10000u)
			return SLOW;
		Write(c, word, uint32_t(w));
		UpdateI(dag, int(i), dag.m[m]);
		return DONE;
	}

	static int ImmediateToUreg(C &c, const Op &op)
	{
		SetReg(c, (op.opcode >> 32) & 0xff, uint32_t(op.opcode));
		return DONE;
	}

	/* Jumps and loops */

	static inline uint32_t Address(C &c, const Op &op) { return 0x20000u + uint32_t(&op - c.m_fastOps.get()); }

	static inline uint32_t Target(C &c, uint64_t w, bool relative)
	{
		return relative ? c.m_core_state.pc + uint32_t(sext(uint32_t(w) & 0xffffff, 24)) : uint32_t(w) & 0xffffff;
	}

	template <int RELATIVE, int CALL> static int Jump(C &c, const Op &op)
	{
		C::sharc_internal_state &s = c.m_core_state;
		uint64_t const w = op.opcode;
		unsigned const cond = op_get_cond(w);
		if (cond != 0x1f && !c.IF_CONDITION_CODE(int(cond)))
			return DONE;
		unsigned const delayed = op_get_jump_j(w);
		s.pc = Address(c, op);
		c.m_fastTarget = Target(c, w, RELATIVE != 0);
		if (CALL)
		{
			c.PUSH_PC();
			s.pcstk = s.pc + (delayed ? 3 : 1);
		}
		return delayed ? JUMP_DELAYED : JUMP;
	}

	// The same to an I register or a near place, with a computation: either
	// before the jump, or instead of it
	template <int RELATIVE, int CALL> static int JumpCompute(C &c, const Op &op)
	{
		C::sharc_internal_state &s = c.m_core_state;
		uint64_t const w = op.opcode;
		unsigned const cond = op_get_cond(w);
		bool const taken = cond == 0x1f || c.IF_CONDITION_CODE(int(cond));
		if (taken == !op_get_jump_e(w))
			op.compute(c, uint32_t(w));
		if (!taken)
			return DONE;
		unsigned const delayed = op_get_jump_j(w);
		s.pc = Address(c, op);
		c.m_fastTarget = RELATIVE ? s.pc + uint32_t(op_get_reladdr(w)) : s.dag2.i[op_get_pmi(w)] + s.dag2.m[op_get_pmm(w)];
		if (CALL)
		{
			c.PUSH_PC();
			s.pcstk = s.pc + (delayed ? 3 : 1);
		}
		return delayed ? JUMP_DELAYED : JUMP;
	}

	static int Return(C &c, const Op &op)
	{
		uint64_t const w = op.opcode;
		unsigned const cond = op_get_cond(w);
		if (cond != 0x1f && !c.IF_CONDITION_CODE(int(cond)))
			return DONE;
		if (uint32_t(w) & 0x7fffff)
			op.compute(c, uint32_t(w));
		c.m_fastTarget = c.POP_PC();
		return op_get_jump_j(w) ? JUMP_DELAYED : JUMP;
	}

	// Jumps to PC + n or to an I register, else computes and moves dreg <-> DM
	template <int RELATIVE, int STORE> static int JumpOrMove(C &c, const Op &op)
	{
		C::sharc_internal_state &s = c.m_core_state;
		uint64_t const w = op.opcode;
		if (c.IF_CONDITION_CODE(int(op_get_cond(w))))
		{
			c.m_fastTarget = RELATIVE ? Address(c, op) + uint32_t(op_get_reladdr(w)) : s.dag2.i[op_get_pmi(w)] + s.dag2.m[op_get_pmm(w)];
			return JUMP;
		}
		unsigned const i = op_get_dmi(w);
		uint32_t const a = s.dag1.i[i];
		if (!DmFast(a))
			return SLOW;
		C::SHARC_REG &r = s.r[(w >> 23) & 0xf];
		uint32_t const v = uint32_t(r.r);
		Compute<OTHER>(c, op);
		if (STORE) Write(c, DmWord(a), v); else r.r = int32_t(Read(c, DmWord(a)));
		UpdateI(s.dag1, int(i), s.dag1.m[op_get_dmm(w)]);
		return DONE;
	}

	template <void (CSHARC::*F)()> static int DoUntil(C &c, const Op &op)
	{
		c.m_core_state.pc = Address(c, op);
		c.m_core_state.opcode = op.opcode & OPCODE;
		(c.*F)();
		return LOOP;
	}

	// MAME's handler, for an instruction that only changes registers
	template <void (CSHARC::*F)()> static int Whole(C &c, const Op &op)
	{
		c.m_core_state.opcode = op.opcode & OPCODE;
		(c.*F)();
		return DONE;
	}

	/* Decoding */

#define SHARC_FAST_BY_COMPUTE(k, ...)                                                                   \
	((k) == NONE ? __VA_ARGS__(NONE) : (k) == FMUL ? __VA_ARGS__(FMUL) : (k) == FADD ? __VA_ARGS__(FADD) :  \
	 (k) == FSUB ? __VA_ARGS__(FSUB) : (k) == FMUL_FADD ? __VA_ARGS__(FMUL_FADD) :                           \
	 (k) == FMUL_FSUB ? __VA_ARGS__(FMUL_FSUB) : (k) == FMUL_DUAL ? __VA_ARGS__(FMUL_DUAL) : __VA_ARGS__(OTHER))

	static int DecodeAndRun(C &c, const Op &op)
	{
		Decode(c, const_cast<Op &>(op));
		return op.run(c, op);
	}

	static void Decode(C &c, Op &op)
	{
		uint32_t const index = uint32_t(&op - c.m_fastOps.get());
		uint32_t const word = PmWord(0x20000u + index);
		uint64_t const w = c.pm_r(index >> 15, index & 0x7fff) & OPCODE;
		uint32_t const lower = (index & 0x8000) | ((((index & 0x7fff) >> 13) * 0x3000) + 0x1000 + (index & 0xfff));
		c.m_fastCode[word >> 6] = c.m_fastCode[lower >> 6] = 1;

		op.opcode = w;
		op.run = op.body = &Slow;
		bool plain = true;          // does not jump
		int const k = Classify(uint32_t(w), op.compute);
		unsigned const cond = op_get_cond(w);
		unsigned const type = unsigned(w >> 39);    // the upper 9 bits
		bool const store = (w >> 31) & 1, pm = (w >> 32) & 1;
		C::FastFn run = nullptr;
		bool conditional = false;   // on the condition in the usual place

		if ((type >> 6) == 1)               // 001xxxxxx
		{
			bool const pmd = (w >> 37) & 1, dmd = (w >> 44) & 1;
#define H(K) (pmd ? (dmd ? &Dual<K, 1, 1> : &Dual<K, 1, 0>) : (dmd ? &Dual<K, 0, 1> : &Dual<K, 0, 0>))
			run = SHARC_FAST_BY_COMPUTE(k, H);
#undef H
		}
		else if ((type >> 1) == 0x01)       // 00000001x
		{
#define H(K) (&ComputeOnly<K>)
			run = SHARC_FAST_BY_COMPUTE(k, H);
#undef H
			conditional = true;
		}
		else if ((type >> 6) == 2)          // 010xxxxxx
		{
			unsigned const ureg = (w >> 23) & 0xff;
			bool const post = (w >> 44) & 1;
			// 48-bit PX, and the registers that do more when written
			if (!(ureg == 0xdb && pm) && (store || PlainWrite(ureg)))
			{
#define H(K) (post ? (pm ? (store ? &Ureg<K, 1, 1, 1> : &Ureg<K, 1, 0, 1>) : (store ? &Ureg<K, 0, 1, 1> : &Ureg<K, 0, 0, 1>)) \
                   : (pm ? (store ? &Ureg<K, 1, 1, 0> : &Ureg<K, 1, 0, 0>) : (store ? &Ureg<K, 0, 1, 0> : &Ureg<K, 0, 0, 0>)))
				run = SHARC_FAST_BY_COMPUTE(k, H);
#undef H
				conditional = true;
			}
		}
		else if ((type >> 5) == 0x06)       // 0110xxxxx
		{
			bool const post = (w >> 38) & 1, d = (w >> 39) & 1, g = (w >> 40) & 1;
#define H(K) (post ? (g ? (d ? &Dreg<K, 1, 1, 1> : &Dreg<K, 1, 0, 1>) : (d ? &Dreg<K, 0, 1, 1> : &Dreg<K, 0, 0, 1>)) \
                   : (g ? (d ? &Dreg<K, 1, 1, 0> : &Dreg<K, 1, 0, 0>) : (d ? &Dreg<K, 0, 1, 0> : &Dreg<K, 0, 0, 0>)))
			run = SHARC_FAST_BY_COMPUTE(k, H);
#undef H
			conditional = true;
		}
		else if ((type >> 5) == 0x07)       // 0111xxxxx
		{
			if (PlainWrite(op_get_ureg_dst(w)))
			{
				bool const always = op_get_cond_ureg(w) == 0x1f;
#define H(K) (always ? &UregToUreg<K> : &UregToUregIf<K>)
				run = SHARC_FAST_BY_COMPUTE(k, H);
#undef H
			}
		}
		else if ((type >> 5) == 0x08)       // 1000xxxxx
		{
			run = pm ? (store ? &ShiftDreg<1, 1> : &ShiftDreg<1, 0>) : (store ? &ShiftDreg<0, 1> : &ShiftDreg<0, 0>);
			conditional = true;
		}
		else if ((type >> 1) == 0x02)       // 00000010x
		{
			run = &ShiftOnly;
			conditional = true;
		}
		else if ((type >> 1) == 0x04)       // 00000100x
		{
			bool const g = (w >> 38) & 1;
#define H(K) (g ? &ComputeModify<K, 1> : &ComputeModify<K, 0>)
			run = SHARC_FAST_BY_COMPUTE(k, H);
#undef H
			conditional = true;
		}
		else if ((type >> 2) == 0x03)       // 0000011xx: direct and relative jumps and calls
		{
			bool const relative = (type >> 1) & 1, call = type & 1;
			plain = false;
			if (call || !(op_get_jump_la(w) || op_get_jump_ci(w)))
				run = relative ? (call ? &Jump<1, 1> : &Jump<1, 0>) : (call ? &Jump<0, 1> : &Jump<0, 0>);
		}
		else if ((type >> 2) == 0x04)       // 0000100xx: the same with a computation
		{
			bool const relative = (type >> 1) & 1, call = type & 1;
			plain = false;
			if (k == NONE)
				op.compute = &ComputeNothing;
			else if (k != OTHER)
				op.compute = &ComputeAlone;
			if (call || !(op_get_jump_la(w) || op_get_jump_ci(w)))
				run = relative ? (call ? &JumpCompute<1, 1> : &JumpCompute<1, 0>) : (call ? &JumpCompute<0, 1> : &JumpCompute<0, 0>);
		}
		else if ((type >> 1) == 0x14)       // 00010100x: bits of a system register
		{
			unsigned const reg = (w >> 32) & 0xf, what = (w >> 37) & 7;
			if ((reg == 0xc || reg == 0xe || reg <= 1) && (what <= 2 || what == 4 || what == 5))
				run = &Whole<&C::sharcop_sysreg_bitop>;
		}
		else if ((type >> 1) == 0x0a)       // 00001010x
		{
			plain = false;
			if (!op_get_jump_e(w))
				run = &Return;
		}
		else if ((type >> 7) == 3)          // 11xxxxxxx
		{
			bool const relative = (type >> 6) & 1, d = (w >> 44) & 1;
			plain = false;
			if (k != NONE && k != OTHER)
				op.compute = &ComputeAlone;
			else if (k == NONE)
				op.compute = &ComputeNothing;
			run = relative ? (d ? &JumpOrMove<1, 1> : &JumpOrMove<1, 0>) : (d ? &JumpOrMove<0, 1> : &JumpOrMove<0, 0>);
		}
		else if ((type >> 1) == 0x0c) { plain = false; run = &DoUntil<&C::sharcop_do_until_counter_imm>; }
		else if ((type >> 1) == 0x0d) { plain = false; run = &DoUntil<&C::sharcop_do_until_counter_ureg>; }
		else if ((type >> 1) == 0x0e) { plain = false; run = &DoUntil<&C::sharcop_do_until>; }
		else if ((type >> 3) == 0x04 || (type >> 6) == 5)   // 000100xxx, 101xxxxxx
		{
			bool const indirect = (type >> 6) == 5;
			unsigned const ureg = (w >> 32) & 0xff;
			bool const g = indirect ? (w >> 44) & 1 : (w >> 41) & 1;
			bool const d = (w >> 40) & 1;
			if (!(ureg == 0xdb && g) && (d || PlainWrite(ureg)))
			{
				if (indirect)
					run = g ? (d ? &UregAt<1, 1, 1> : &UregAt<1, 0, 1>) : (d ? &UregAt<0, 1, 1> : &UregAt<0, 0, 1>);
				else
					run = g ? (d ? &UregAt<1, 1, 0> : &UregAt<1, 0, 0>) : (d ? &UregAt<0, 1, 0> : &UregAt<0, 0, 0>);
			}
		}
		else if ((type >> 5) == 0x09)       // 1001xxxxx
			run = ((w >> 37) & 1) ? &ImmediateToMemory<1> : &ImmediateToMemory<0>;
		else if ((type >> 1) == 0x0f)       // 00001111x
		{
			if (PlainWrite((w >> 32) & 0xff))
				run = &ImmediateToUreg;
		}
		else if (type == 0x2c)              // 000101100
			run = ((w >> 38) & 1) ? &Modify<1> : &Modify<0>;
		else if (type == 0)
			run = &Nop;

		if (!run)
		{
			return;                 // MAME's handler; it may jump
		}
		op.body = run;
		op.run = (conditional && cond != 0x1f) ? &Conditional : run;
		if (plain)
			op.opcode |= PLAIN;
	}

	static void ComputeNothing(C &, uint32_t) {}
	static void ComputeAlone(C &c, uint32_t w) { SlowFloat<OTHER>(c, w); }
};

// A word of internal memory that holds code has been written: the instructions
// that use it are decoded again
void CSHARC::FastInvalidate(uint32_t w)
{
	if (!m_fastOps || !m_fastCode[w >> 6])
		return;
	uint32_t const page = (w & 0x7fff) >> 12, group = page / 3, part = page % 3;
	for (uint32_t slot = group * 2 + (part == 2); slot <= group * 2 + (part != 0) && slot < 5; slot++)
	{
		FastOp &op = m_fastOps[(w & 0x8000) | (slot << 12) | (w & 0xfff)];
		op.run = &SHARCFast::DecodeAndRun;
		op.opcode &= ~SHARCFast::PLAIN;     // (it may be the one now running)
	}
}

void CSHARC::FastInvalidateAll()
{
	memset(m_fastCode, 0, sizeof(m_fastCode));
	m_fastLoop.valid = false;
	if (!m_fastOps)
		return;
	for (uint32_t i = 0; i < FAST_OPS; i++)
	{
		FastOp &op = m_fastOps[i];
		bool const code = i < FAST_RANGE && (i & 0x7fff) < 0x5000;
		op.run = code ? &SHARCFast::DecodeAndRun : &SHARCFast::Slow;
		op.body = &SHARCFast::Slow;
		op.compute = &SHARCFast::ComputeNothing;
		op.opcode = 0;
	}
}

bool CSHARC::FastPossible() const
{
	const sharc_internal_state &s = m_core_state;
	return s.faddr == s.daddr + 1 && s.nfaddr == s.daddr + 2 && s.daddr - 0x20000u < FAST_RANGE &&
		s.systemreg_latency_cycles <= 0 && !(s.dma_status & ((1 << 6) | (1 << 7))) && m_iop_delay_cycles <= 0 && !m_trace;
}

// Runs instructions while that is possible. Returns
//   0: the next one has to be fetched and run by execute_run()
//   1: the next one has been fetched, and has to be run by execute_run()
//   2: the slice is over
int CSHARC::RunFast()
{
	if (!m_fastOps)
	{
		m_fastOps.reset(new FastOp[FAST_OPS]);
		FastInvalidateAll();
	}

	struct FloatMode
	{
		HostFloatMode const m_mode;
		explicit FloatMode(bool truncate) : m_mode(GetHostFloatMode()) { SetHostFloatMode(SHARCFloatMode(truncate)); }
		~FloatMode() { SetHostFloatMode(m_mode); }
	} floatMode((m_core_state.mode1 & MODE1_TRUNCATE) != 0);

	sharc_internal_state &s = m_core_state;
	FastOp *const ops = m_fastOps.get();
	FastOp *op = ops + (s.daddr - 0x20000u);
	int icount = s.icount;

	// ASTAT before each of the last instructions, by the count at that time
	uint32_t history[4];
	history[icount & 3] = s.astat;
	history[(icount + 1) & 3] = s.astat_old;
	history[(icount + 2) & 3] = s.astat_old_old;
	history[(icount + 3) & 3] = s.astat_old_old_old;

	// The last instruction of the loop we are in, if any (one out of the range
	// is not reached here)
	FastOp *const none = ops + FAST_OPS;
	auto const loop_end = [&]
	{
		uint32_t const end = s.laddr.addr - 0x20000u;
		return (s.stky & LSEM) || end >= FAST_RANGE ? none : ops + end;
	};
	FastOp *loopEnd = loop_end();

	auto const address = [ops](const FastOp *p) { return 0x20000u + uint32_t(p - ops); };
	auto const pipeline = [&s](uint32_t decode, uint32_t fetch, uint32_t next) { s.daddr = decode; s.faddr = fetch; s.nfaddr = next; };

	// After an access to the bus: it may have changed the count (EndSlice())
	auto const accessed = [&]
	{
		if (s.icount == icount)
			return;
		uint32_t const h[3] = { history[icount & 3], history[(icount + 1) & 3], history[(icount + 2) & 3] };
		icount = s.icount;
		for (int i = 0; i < 3; i++)
			history[(icount + i) & 3] = h[i];
	};

	const FastOp *last = nullptr;   // the last instruction that has run, or is to run
	int result;

	for (;;)
	{
		// Straight on
		FastOp *const first = op;
		int what = SHARCFast::DONE;
		while (icount > 0 && op != loopEnd)
		{
			history[icount & 3] = s.astat;
			s.icount = icount;
			what = op->run(*this, *op);
			if (__builtin_expect(what != SHARCFast::DONE, 0))
			{
				if (what != SHARCFast::ACCESSED)
					break;
				accessed();
				what = SHARCFast::DONE;
			}
			op++;
			icount--;
		}
		uint32_t const at = address(op);
		if (op != first)
		{
			last = op - 1;
			s.pc = at - 1;
		}

		if (what == SHARCFast::DONE)
		{
			if (icount <= 0)
			{
				pipeline(at, at + 1, at + 2);
				result = 2;
				break;
			}

			// The last instruction of a loop. As in execute_run(), the jump back
			// comes before it.
			if (op->run == &SHARCFast::DecodeAndRun)
				SHARCFast::Decode(*this, *op);
			if (!(op->opcode & SHARCFast::PLAIN) || s.pcstk - 0x20000u >= FAST_RANGE)
			{
				pipeline(at, at + 1, at + 2);
				result = 0;
				break;
			}
			history[icount & 3] = s.astat;
			bool done;
			if (s.laddr.loop_type == 0)
			{
				uint32_t const astat = s.astat;
				if (at - s.pcstk > 2)
					s.astat = history[(icount + 2) & 3];
				done = DO_CONDITION_CODE(int(s.laddr.code)) != 0;
				s.astat = astat;
			}
			else
				done = --s.curlcntr == 0;
			uint32_t next = at + 1;
			s.pc = at;
			if (done)
			{
				POP_LOOP();
				POP_PC();
				loopEnd = loop_end();
			}
			else
				s.pc = next = s.pcstk;
			last = op;
			s.icount = icount;
			what = op->run(*this, *op);
			if (what == SHARCFast::ACCESSED)
				accessed();
			else if (what != SHARCFast::DONE)               // (SLOW)
			{
				pipeline(next, next + 1, next + 2);
				result = 1;
				break;
			}
			icount--;
			// A loop that goes on until something happens
			if (next != at + 1 && s.laddr.loop_type == 0 && at - next < 64 && icount > 0)
				icount = FastSkipLoop(at, icount, history);
			op = ops + (next - 0x20000u);
			continue;
		}

		last = op;
		if (what == SHARCFast::SLOW)
		{
			s.pc = at;
			pipeline(at + 1, at + 2, at + 3);
			result = 1;
			break;
		}

		icount--;
		if (what == SHARCFast::LOOP)
		{
			s.pc = at;
			loopEnd = loop_end();
			op++;
			continue;
		}

		uint32_t const target = m_fastTarget;
		if (what == SHARCFast::JUMP_DELAYED)
		{
			s.pc = at;
			s.delay_slot1 = at;
			s.delay_slot2 = at + 1;
			result = -1;
			for (uint32_t slot = 0; slot < 2; slot++)
			{
				op++;
				if (op->run == &SHARCFast::DecodeAndRun)
					SHARCFast::Decode(*this, *op);
				if (icount <= 0 || op == loopEnd || !(op->opcode & SHARCFast::PLAIN))
				{
					result = icount <= 0 ? 2 : 0;
					pipeline(at + 1 + slot, slot ? target : at + 2, slot ? target + 1 : target);
					break;
				}
				history[icount & 3] = s.astat;
				s.pc = at + 1 + slot;
				last = op;
				s.icount = icount;
				what = op->run(*this, *op);
				if (what == SHARCFast::ACCESSED)
					accessed();
				else if (what != SHARCFast::DONE)           // (SLOW)
				{
					result = 1;
					pipeline(slot ? target : at + 2, slot ? target + 1 : target, slot ? target + 2 : target + 1);
					break;
				}
				icount--;
			}
			if (result >= 0)
				break;
		}
		else
			s.pc = target;

		// Back a little: is this a loop that waits?
		if (at - target < 64 && icount > 0)
			icount = FastSkipLoop(at, icount, history);

		if (target - 0x20000u >= FAST_RANGE)
		{
			pipeline(target, target + 1, target + 2);
			result = icount <= 0 ? 2 : 0;
			break;
		}
		op = ops + (target - 0x20000u);
	}

	s.icount = icount;
	if (last)
		s.opcode = last->opcode & SHARCFast::OPCODE;
	// (after a fetch, the instruction to run counts as the last one)
	int const newest = result == 1 ? icount : icount + 1;
	s.astat_old = history[newest & 3];
	s.astat_old_old = history[(newest + 1) & 3];
	s.astat_old_old_old = history[(newest + 2) & 3];
	return result;
}

// After a jump back, from the address "from" (also at the end of a loop). If the last jump was the same one
// and all registers are as they were then, with no write and nothing but fast
// instructions in between, the program goes around until something changes
// from outside, which is not before the next slice: whole rounds are taken off
// the count. (The last few are run, for the history of ASTAT.)
int CSHARC::FastSkipLoop(uint32_t from, int icount, uint32_t (&history)[4])
{
	const sharc_internal_state &s = m_core_state;
	FastLoop &loop = m_fastLoop;
	bool const touched = m_fastTouched;
	m_fastTouched = false;

	if (loop.from != from)
	{
		loop.from = from;
		loop.misses = 0;
		loop.valid = false;
	}
	else if (loop.misses >= 8)
		return icount;                  // it does other things

	// Registers, stacks and address generators; then the status registers
	constexpr size_t begin = offsetof(sharc_internal_state, r), size = offsetof(sharc_internal_state, dma) - begin;
	static_assert(size <= sizeof(loop.registers), "FastLoop::registers is too small");
	const uint8_t *const registers = reinterpret_cast<const uint8_t *>(&s) + begin;
	uint32_t const status[6] = { s.astat, s.stky, s.irptl, s.ustat1, s.ustat2, s.mode1 };

	if (loop.valid && !touched && loop.px == s.px && !memcmp(loop.status, status, sizeof(status)) && !memcmp(loop.registers, registers, size))
	{
		int const length = loop.count - icount;
		int const rounds = icount / length - 3;
		m_waiting = true;
		loop.misses = 0;
		if (rounds > 0)
		{
			uint32_t const h[3] = { history[(icount + 1) & 3], history[(icount + 2) & 3], history[(icount + 3) & 3] };
			icount -= rounds * length;
			m_skipped += uint32_t(rounds * length);
			for (int i = 0; i < 3; i++)
				history[(icount + 1 + i) & 3] = h[i];
		}
		loop.count = icount;
		return icount;
	}

	if (touched || loop.valid)
		loop.misses++;
	if (touched)
	{
		loop.valid = false;
		return icount;
	}
	loop.valid = true;
	loop.count = icount;
	loop.px = s.px;
	memcpy(loop.status, status, sizeof(status));
	memcpy(loop.registers, registers, size);
	return icount;
}
