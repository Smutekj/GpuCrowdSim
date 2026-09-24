#ifndef COMMAND_BUFFERS_H 
#define COMMAND_BUFFERS_H 

struct ComputeDispatchIndirectCommand {
    uint num_groups_x;
    uint num_groups_y;
    uint num_groups_z;
};

struct DrawArraysIndirectCommand {
    uint count;
    uint instance_count;
    uint first;
    uint base_instance;
};

layout(std430, binding = PARTICLES_DRAW_DISPATCH_BUFFER_BINDING )buffer DrawCommandBuffer {
    DrawArraysIndirectCommand draw_command[PARTICLES_DRAW_DISPATCH_BUFFER_SIZE];
};

layout(std430, binding = PARTICLES_COMMAND_DISPATCH_BUFFER_BINDING )buffer DispatchCommandBuffer
{
    ComputeDispatchIndirectCommand dispatch_command[PARTICLES_COMMAND_DISPATCH_BUFFER_SIZE];
};

#endif //COMMAND_BUFFERS_H 