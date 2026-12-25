#pragma once
// Optional OpenCL 1.2 path for the two orthographic sun depth maps.
// Scene construction, the moving camera and secondary rays stay on Embree.
#define CL_TARGET_OPENCL_VERSION 120
#include <CL/cl.h>
#include <fstream>
#include <stdexcept>
namespace gpuSun {
inline void check(cl_int status){
    if(status!=CL_SUCCESS) throw std::runtime_error("OpenCL error "+std::to_string(status));
}

template<typename T, auto release> struct Handle {
    T value=nullptr;
    Handle()=default;
    Handle(const Handle&)=delete;
    ~Handle(){ if(value) release(value); }
};
using Buffer=Handle<cl_mem,clReleaseMemObject>;

struct Pipeline {
    Handle<cl_context,clReleaseContext> context;
    Handle<cl_command_queue,clReleaseCommandQueue> queue;
    Handle<cl_program,clReleaseProgram> program;
    Handle<cl_kernel,clReleaseKernel> kernel;
    Pipeline(){
        cl_uint n=0;
        check(clGetPlatformIDs(0,nullptr,&n));
        vector<cl_platform_id> platforms(n);
        check(clGetPlatformIDs(n,platforms.data(),nullptr));
        cl_device_id gpu=nullptr;
        for(auto platform:platforms)
            if(clGetDeviceIDs(platform,CL_DEVICE_TYPE_GPU,1,&gpu,nullptr)==CL_SUCCESS) break;
        if(!gpu) throw std::runtime_error("No OpenCL GPU");
        char name[256]={};
        check(clGetDeviceInfo(gpu,CL_DEVICE_NAME,sizeof(name),name,nullptr));
        fprintf(stderr,"Sun maps: OpenCL GPU %s\n",name);
        cl_int err;
        context.value=clCreateContext(nullptr,1,&gpu,nullptr,nullptr,&err);
        check(err);
        queue.value=clCreateCommandQueue(context.value,gpu,0,&err);
        check(err);
        std::ifstream file("src/sun_opencl.cl");
        if(!file) throw std::runtime_error("Missing src/sun_opencl.cl");
        string source((std::istreambuf_iterator<char>(file)),{});
        const char* text=source.c_str();
        program.value=clCreateProgramWithSource(context.value,1,&text,nullptr,&err);
        check(err);
        err=clBuildProgram(program.value,1,&gpu,"-cl-std=CL1.2",nullptr,nullptr);
        if(err){
            size_t len=0;
            clGetProgramBuildInfo(program.value,gpu,CL_PROGRAM_BUILD_LOG,0,nullptr,&len);
            vector<char> log(len+1);
            clGetProgramBuildInfo(program.value,gpu,CL_PROGRAM_BUILD_LOG,len,log.data(),nullptr);
            fprintf(stderr,"%s\n",log.data());
            check(err);
        }
        kernel.value=clCreateKernel(program.value,"shadow",&err);
        check(err);
    }
    template<class T> void arg(uint index,T value){
        check(clSetKernelArg(kernel.value,index,sizeof(T),&value));
    }
    void upload(Buffer& target,uint index,size_t bytes,const void* data,cl_mem_flags flags=CL_MEM_READ_ONLY){
        cl_int err;
        target.value=clCreateBuffer(context.value,flags|CL_MEM_COPY_HOST_PTR,bytes,const_cast<void*>(data),&err);
        check(err);
        arg(index,target.value);
    }

    void draw(const Mesh& m,const Pose* poses,size_t instances,float time){
        if(!instances || m.face.empty()) return;
        static_assert(sizeof(V)==12 && sizeof(Tri)==12 && sizeof(Pose)==48);
        vector<V> moving;
        if(m.moving){
            moving.resize(m.p.size());
            for(size_t i=0;i<m.p.size();i++) moving[i]=mix(m.p[i],m.q[i],time);
        }
        Buffer verts,faces,transforms;
        upload(verts,0,m.p.size()*sizeof(V),m.moving?moving.data():m.p.data());
        upload(faces,1,m.face.size()*sizeof(Tri),m.face.data());
        upload(transforms,2,instances*sizeof(Pose),poses);
        arg(6,uint(m.face.size()));
        // Limit dispatch size on desktop GPUs. Complete a mesh before
        // releasing its host-side buffers to bound peak VRAM.
        size_t total=m.face.size()*instances;
        for(size_t offset=0;offset<total;){
            size_t count=min(total-offset,size_t(1<<20));
            check(clEnqueueNDRangeKernel(queue.value,kernel.value,1,&offset,&count,nullptr,0,nullptr,nullptr));
            offset+=count;
        }
        check(clFinish(queue.value));
    }
    void run(vector<float>& pixels,int size,V center,V h,V v,V axis,float high){
        struct {V c,h,v,axis;float high;} camera{center,h,v,axis,high};
        Buffer params,depth;
        size_t bytes=pixels.size()*sizeof(float);
        std::fill(pixels.begin(),pixels.end(),150.f);
        upload(params,3,sizeof(camera),&camera);
        upload(depth,4,bytes,pixels.data(),CL_MEM_READ_WRITE);
        arg(5,size);
        const Pose identity{X,Y,Z,O};
        float time=rayhit(center,-axis,150).ray.time;
        for(auto m:{&land,&wind,&arbour}) draw(*m,&identity,1,time);
        for(size_t i=0;i<species.size();++i){
            auto& s=species[i];
            if(s.pose.empty() || s.data.face.empty()) continue;
            const auto& rig=plantmotion::bank[i];
            if(rig.growth.empty()) draw(s.data,s.pose.data(),s.pose.size(),time);
            else {
                vector<Pose> poses=s.pose;
                for(size_t j=0;j<poses.size();++j){
                    auto& a=poses[j];
                    const auto& b=rig.closing[j];
                    a={mix(a.x,b.x,time),mix(a.y,b.y,time),mix(a.z,b.z,time),mix(a.p,b.p,time)};
                }
                draw(s.data,poses.data(),poses.size(),time);
            }
        }
        check(clEnqueueReadBuffer(queue.value,depth.value,CL_TRUE,0,bytes,pixels.data(),0,nullptr,nullptr));
        for(auto& t:pixels) t=high-t;
        fprintf(stderr,"OpenCL sun map %d x %d complete\n",size,size);
    }
};
} // namespace gpuSun
