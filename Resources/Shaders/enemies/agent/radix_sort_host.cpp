// Host-side driver (C++, OpenGL 4.3+). Assumes you already have a GL context,
// loaded functions (glad/glew), and a helper to compile a compute program.
#include <utility>
#include <cstdint>

struct RadixSorter {
    GLuint progCount, progScan, progScatter;
    GLuint keys[2], vals[2];   // ping-pong buffers (SSBOs), capacity >= maxCount
    GLuint hist;               // 16 * ceil(maxCount/256) uints
    static constexpr uint32_t TILE = 256;

    // Returns index (0 or 1) of the buffer pair that holds the sorted result.
    // keyBits = number of significant bits in your keys (e.g. 20 for 1M cells).
    int sort(uint32_t count, uint32_t keyBits) {
        uint32_t groups  = (count + TILE - 1) / TILE;
        uint32_t entries = 16 * groups;
        uint32_t passes  = (keyBits + 3) / 4;
        int in = 0;

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, hist);

        for (uint32_t p = 0; p < passes; ++p) {
            uint32_t shift = p * 4;
            int out = in ^ 1;

            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, keys[in]);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, vals[in]);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, keys[out]);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, vals[out]);

            glUseProgram(progCount);
            glUniform1ui(glGetUniformLocation(progCount, "uCount"), count);
            glUniform1ui(glGetUniformLocation(progCount, "uShift"), shift);
            glUniform1ui(glGetUniformLocation(progCount, "uNumGroups"), groups);
            glDispatchCompute(groups, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

            glUseProgram(progScan);
            glUniform1ui(glGetUniformLocation(progScan, "uNumEntries"), entries);
            glDispatchCompute(1, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

            glUseProgram(progScatter);
            glUniform1ui(glGetUniformLocation(progScatter, "uCount"), count);
            glUniform1ui(glGetUniformLocation(progScatter, "uShift"), shift);
            glUniform1ui(glGetUniformLocation(progScatter, "uNumGroups"), groups);
            glDispatchCompute(groups, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

            in = out;
        }
        return in;
    }
};

// Usage per frame:
//   1. A "cellKey" kernel writes keys[0][i] = cellIndex(pos[i]), vals[0][i] = i
//   2. int r = sorter.sort(numAgents, 20);   // 1024x1024 grid -> 20 bits
//   3. A "cellStart" kernel: for each i, if keys[r][i] != keys[r][i-1],
//      cellStart[keys[r][i]] = i  (and cellEnd for the previous key).
//   4. Neighbor loop walks vals[r][cellStart..cellEnd) to get particle ids.
//      Better: also reorder pos/vel by vals[r] so reads are coalesced.
