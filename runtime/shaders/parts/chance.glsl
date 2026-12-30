uint scrambled(uint number)
{
    number ^= number >> 16;
    number *= 2146121005u;
    number ^= number >> 15;
    number *= 2221713035u;
    return number ^ number >> 16;
}

vec4 chances(uint number)
{
    return vec4(uvec4(scrambled(number * 4u), scrambled(number * 4u + 1u), scrambled(number * 4u + 2u), scrambled(number * 4u + 3u)) >> 8) / 16777216.0;
}
