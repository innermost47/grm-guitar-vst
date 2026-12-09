// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// state_space.hpp
//
// A small linear circuit x' = A x + B u, y = C x, run sample by sample. It is discretized exactly for an input that
// moves in straight lines between samples (first-order hold, Franklin & Powell, "Digital Control of Dynamic
// Systems", 3rd ed., §6.3.2): the matrix exponential of the augmented system
//     [ A T  B T  0 ]          [ Phi  G1  G2 ]
//     [  0    0   I ]   ->     [  0    I   I ]
//     [  0    0   0 ]          [  0    0   I ]
// gives x[k+1] = Phi x[k] + (G1 - G2) u[k] + G2 u[k+1]. Unlike the bilinear transform, a stiff pole (a pot at its
// end stop: ohms against picofarads) decays at once instead of ringing at Nyquist, and nothing is warped.
// Straight lines between the samples lose highs against the band-limited signal they stand for: sinc^2(f / fs),
// -0.45 dB at 6 kHz at 48 kHz. Each sample is first pre-emphasised, (1 + 2a) u[k] - a (u[k-1] + u[k+1]) with
// a = 1/12 (sinc^2 = 1 - (pi f / fs)^2 / 3 + ...): what is left is of the fourth order (-0.03 dB at 6 kHz), for one
// sample of delay.
// The exponential: scaling and squaring of a diagonal Pade approximant (Moler & Van Loan, SIAM Review 45, 2003).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace grmg
{

	class StateSpace
	{
	public:
		static constexpr int MAX_STATES = 6, MAX_INPUTS = 3;
		using Matrix = std::array<std::array<double, MAX_STATES>, MAX_STATES>;
		using InputMatrix = std::array<std::array<double, MAX_INPUTS>, MAX_STATES>;

		// the continuous system (n states, m inputs) sampled every `T` seconds; the state is kept (a knob that turns
		// changes the circuit, not the charges and currents in it)
		void set(const Matrix &A, const InputMatrix &B, const std::array<double, MAX_STATES> &C, int n, int m, double T)
		{
			const int K = n + 2 * m;
			Big M{};
			for (int i = 0; i < n; ++i)
			{
				for (int j = 0; j < n; ++j)
					M[i][j] = A[i][j] * T;
				for (int j = 0; j < m; ++j)
					M[i][n + j] = B[i][j] * T;
			}
			for (int j = 0; j < m; ++j)
				M[n + j][n + m + j] = 1.0;
			const Big E = expm(M, K);
			for (int i = 0; i < n; ++i)
			{
				for (int j = 0; j < n; ++j)
					phi_[i][j] = E[i][j];
				for (int j = 0; j < m; ++j)
				{
					g2_[i][j] = E[i][n + m + j];
					g0_[i][j] = E[i][n + j] - g2_[i][j];
				}
			}
			c_ = C;
			if (n != n_ || m != m_)
				reset();
			n_ = n;
			m_ = m;
		}

		void reset()
		{
			x_.fill(0.0);
			u_.fill(0.0);
			in_.fill(0.0);
			before_.fill(0.0);
		}

		// one sample: the inputs now, the output one sample ago (the pre-emphasis looks one sample ahead)
		double process(const double *u)
		{
			std::array<double, MAX_INPUTS> v{};
			for (int j = 0; j < m_; ++j)
			{
				v[j] = (1.0 + 2.0 * EMPHASIS) * in_[j] - EMPHASIS * (before_[j] + u[j]);
				before_[j] = in_[j];
				in_[j] = u[j];
			}
			std::array<double, MAX_STATES> next{};
			for (int i = 0; i < n_; ++i)
			{
				double s = 0.0;
				for (int j = 0; j < n_; ++j)
					s += phi_[i][j] * x_[j];
				for (int j = 0; j < m_; ++j)
					s += g0_[i][j] * u_[j] + g2_[i][j] * v[j];
				next[i] = s;
			}
			double y = 0.0;
			for (int i = 0; i < n_; ++i)
			{
				x_[i] = next[i];
				y += c_[i] * next[i];
			}
			for (int j = 0; j < m_; ++j)
				u_[j] = v[j];
			return y;
		}

		int states() const { return n_; }
		int inputs() const { return m_; }

	private:
		static constexpr int BIG = MAX_STATES + 2 * MAX_INPUTS;
		static constexpr double EMPHASIS = 1.0 / 12.0;
		using Big = std::array<std::array<double, BIG>, BIG>;

		static Big multiply(const Big &a, const Big &b, int K)
		{
			Big r{};
			for (int i = 0; i < K; ++i)
				for (int k = 0; k < K; ++k)
				{
					const double aik = a[i][k];
					if (aik == 0.0)
						continue;
					for (int j = 0; j < K; ++j)
						r[i][j] += aik * b[k][j];
				}
			return r;
		}

		// Q^-1 P by Gauss-Jordan elimination with partial pivoting
		static Big solve(Big Q, Big P, int K)
		{
			for (int c = 0; c < K; ++c)
			{
				int p = c;
				for (int r = c + 1; r < K; ++r)
					if (std::abs(Q[r][c]) > std::abs(Q[p][c]))
						p = r;
				std::swap(Q[c], Q[p]);
				std::swap(P[c], P[p]);
				const double d = Q[c][c];
				for (int j = 0; j < K; ++j)
				{
					Q[c][j] /= d;
					P[c][j] /= d;
				}
				for (int r = 0; r < K; ++r)
				{
					if (r == c || Q[r][c] == 0.0)
						continue;
					const double f = Q[r][c];
					for (int j = 0; j < K; ++j)
					{
						Q[r][j] -= f * Q[c][j];
						P[r][j] -= f * P[c][j];
					}
				}
			}
			return P;
		}

		static Big expm(Big M, int K)
		{
			double norm = 0.0; // the largest row sum
			for (int i = 0; i < K; ++i)
			{
				double s = 0.0;
				for (int j = 0; j < K; ++j)
					s += std::abs(M[i][j]);
				norm = std::max(norm, s);
			}
			const int squarings = norm > 0.5 ? (int)std::ceil(std::log2(norm / 0.5)) : 0;
			const double scale = std::ldexp(1.0, -squarings);
			for (int i = 0; i < K; ++i)
				for (int j = 0; j < K; ++j)
					M[i][j] *= scale;
			// the (6, 6) Pade approximant: c_k = c_(k-1) (q - k + 1) / (k (2q - k + 1))
			constexpr int Q = 6;
			Big P{}, D{}, power{};
			for (int i = 0; i < K; ++i)
				P[i][i] = D[i][i] = power[i][i] = 1.0;
			double c = 1.0;
			for (int k = 1; k <= Q; ++k)
			{
				c *= (double)(Q - k + 1) / (double)(k * (2 * Q - k + 1));
				power = multiply(power, M, K);
				const double sign = (k % 2 == 0) ? 1.0 : -1.0;
				for (int i = 0; i < K; ++i)
					for (int j = 0; j < K; ++j)
					{
						P[i][j] += c * power[i][j];
						D[i][j] += sign * c * power[i][j];
					}
			}
			Big E = solve(D, P, K);
			for (int s = 0; s < squarings; ++s)
				E = multiply(E, E, K);
			return E;
		}

		Matrix phi_{};
		InputMatrix g0_{}, g2_{};
		std::array<double, MAX_STATES> c_{}, x_{};
		std::array<double, MAX_INPUTS> u_{}, in_{}, before_{}; // the last pre-emphasised input, the last two raw ones
		int n_ = 0, m_ = 0;
	};

} // namespace grmg
