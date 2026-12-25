// One work item per triangle/instance. Project into the orthographic
// light camera, intersect covered pixel centres and keep the nearest hit.
float3 projectVertex(global const float *vertices, uint id,
                     global const float *pose, constant float *camera, int size) {
    float3 p = vload3(id, vertices);
    float3 q = vload3(3, pose) + p.x*vload3(0, pose)
             + p.y*vload3(1, pose) + p.z*vload3(2, pose) - vload3(0, camera);
    float mid = (size-1)*.5f;
    return (float3)(dot(q,vload3(1,camera))+mid, dot(q,vload3(2,camera))+mid,
                    camera[12]-dot(q,vload3(3,camera)));
}
float area2(float2 p, float2 q) { return p.x*q.y-p.y*q.x; }

kernel void shadow(global const float *vertices, global const uint *indices,
                   global const float *poses, constant float *camera,
                   global uint *depth, int size, uint faces) {
    size_t task = get_global_id(0);
    global const float *pose = poses + 12*(task/faces);
    uint3 ids = vload3(task%faces, indices);
    float3 a = projectVertex(vertices,ids.x,pose,camera,size);
    float3 b = projectVertex(vertices,ids.y,pose,camera,size);
    float3 c = projectVertex(vertices,ids.z,pose,camera,size);
    float2 lo = ceil(fmax((float2)(0), fmin(a.xy,fmin(b.xy,c.xy))));
    float2 hi = floor(fmin((float2)(size-1), fmax(a.xy,fmax(b.xy,c.xy))));
    if (any(lo>hi)) return;
    float3 ab=b-a, ac=c-a;
    float det=area2(ab.xy,ac.xy);
    if (det==0.f) return;
    for(int y=(int)lo.y; y<=(int)hi.y; ++y)
        for(int x=(int)lo.x; x<=(int)hi.x; ++x) {
            float2 q=(float2)(x,y)-a.xy;
            float u=area2(q,ac.xy)/det, v=area2(ab.xy,q)/det;
            if(u<0.f || v<0.f || u+v>1.f) continue;
            float t=a.z+u*ab.z+v*ac.z;
            // Positive IEEE-754 distances have the same order as uint bits.
            if(t>=.0001f && t<=150.f) atomic_min(depth+y*size+x,as_uint(t));
        }
}
