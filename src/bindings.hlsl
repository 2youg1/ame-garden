#if !defined(CLOSING_SUN) && !defined(POND_LIGHT) && !defined(PETAL_CLOSEST) && !defined(GROUND_CLOSEST) && !defined(SNOW_CLOSEST) && !defined(FOLIAGE_CLOSEST)
StructuredBuffer<float4> faceTable : register(t2);
#endif
RaytracingAccelerationStructure world : register(t0);
#ifdef FOLD_PAIR
ByteAddressBuffer splitPaths : register(t1);
#else
StructuredBuffer<float4> probes : register(t1);
#endif
RWStructuredBuffer<float> outputValues : register(u0);
cbuffer Settings : register(b0) {
    float4 center, axis, horizontal, vertical;
    uint offset, count, dimension, samples;
#ifdef FOLIAGE_CLOSEST
    float frameSunshine;
#endif
};

RWByteAddressBuffer records : register(u1);
