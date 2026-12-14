#pragma once
#include <cmath>

namespace LF12
{
// Visual variation from an existing counter. Does not advance any random stream.
inline float Variation(unsigned Index)
{
    unsigned X = Index + 0x9e3779b9u;
    X ^= X >> 16;
    X *= 0x7feb352du;
    X ^= X >> 15;
    return .78f + .22f * (float(X & 65535u) / 65535.f);
}
inline float Ease(float X)
{
    return X <= 0.f ? 0.f : X >= 1.f ? 1.f : X*X*(3.f-2.f*X);
}
inline float CloseEyes(float T)
{
    return Ease(T/.046f) * (1.f-Ease((T-.105f)/.176f));
}
inline float Brace(float T)
{
    return Ease(T/.12f) * (1.f-Ease((T-.16f)/.58f));
}
inline float Settle(float T)
{
    return Ease((T-.08f)/.18f) * (1.f-Ease((T-.26f)/.62f));
}
inline float PoolFront(float T)
{
    return .16f + .49f*(1.f-std::exp(-2.1f*T)) + .35f*(1.f-std::exp(-.21f*T));
}
inline float Flare(float T, float Span)
{
    return Span>0.f ? 1.f-Ease((T/Span-.13f)/.87f) : 0.f;
}
inline float Mist(float Age, float Hidden, float Fade, float Seed)
{
    const float X=(Age-Hidden)/(Fade>.001f?Fade:.001f);
    return Ease((X-.28f*Seed)/(.72f+.28f*Seed));
}
inline float Mount(float T, float Rate)
{
    if (T<=0.f || T>=.32f) return 0.f;
    return std::exp(-18.f*T)*std::sin(Rate*T)*(1.f-Ease((T-.22f)*10.f));
}
}
