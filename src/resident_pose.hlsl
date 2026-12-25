// Interpolate fixed shutter endpoints in place of one CPU pass + upload.
// Structured float3 matches the packed 12-byte DXR position stride.
StructuredBuffer<float3> startPose : register(t1);
StructuredBuffer<float3> endPose : register(t2);
RWStructuredBuffer<float3> currentPose : register(u0);
cbuffer PoseConstants : register(b0) { uint vertices; float instant; };
[numthreads(128,1,1)]
void ResidentPose(uint index:SV_DispatchThreadID) {
    if(index>=vertices)return;
    precise float3 a=startPose[index];
    precise float3 p=a+(endPose[index]-a)*instant;
    currentPose[index]=p;
}
