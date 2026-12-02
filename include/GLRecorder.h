// gl_recorder.h - header-only OpenGL screen recorder using async PBO readback
// piped into FFmpeg.
//
// Requirements:
//   - OpenGL 3.0+ context (glMapBufferRange). Include your GL loader
//     (glad / GLEW / etc.) BEFORE including this header.
//   - ffmpeg available in PATH.
//
// Usage:
//   GLRecorder rec;
//   rec.start(fbWidth, fbHeight, 60, "out.mp4");
//   while (running) {
//       render();
//       rec.capture();          // call BEFORE swapping buffers
//       swapBuffers();
//   }
//   rec.stop();                 // call while the GL context is still current
//
// Build: link with -pthread

#pragma once

#include <csignal>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class GLRecorder
{
public:
    GLRecorder() = default;
    ~GLRecorder() { stop(); }
    GLRecorder(const GLRecorder &) = delete;
    GLRecorder &operator=(const GLRecorder &) = delete;

    // encoderArgs: everything FFmpeg needs after "-c:v", e.g.
    //   "libx264 -preset veryfast -crf 18"
    //   "h264_nvenc -preset p4 -cq 20"
    bool start(int width, int height, int fps, const std::string &outPath,
               const std::string &encoderArgs = "libx264 -preset veryfast -crf 18")
    {
        if (running_)
            return false;

        width_ = width;
        height_ = height;
        frameBytes_ = static_cast<size_t>(width) * height * 4; // BGRA

        // A dead ffmpeg would otherwise kill us with SIGPIPE on fwrite.
        std::signal(SIGPIPE, SIG_IGN);

        // vflip: GL origin is bottom-left. crop: yuv420p needs even dimensions.
        std::string cmd =
            "ffmpeg -y -loglevel error -f rawvideo -pixel_format bgra"
            " -video_size " +
            std::to_string(width) + "x" + std::to_string(height) +
            " -framerate " + std::to_string(fps) +
            " -i - -vf 'vflip,crop=trunc(iw/2)*2:trunc(ih/2)*2'"
            " -c:v " +
            encoderArgs +
            " -pix_fmt yuv420p \"" + outPath + "\"";

        pipe_ = popen(cmd.c_str(), "w");
        if (!pipe_)
            return false;

        // Create the ring of pixel-pack buffers.
        glGenBuffers(kNumPBOs, pbos_);
        for (int i = 0; i < kNumPBOs; ++i)
        {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pbos_[i]);
            glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(frameBytes_),
                         nullptr, GL_STREAM_READ);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);

        issued_ = read_ = 0;
        done_ = false;
        running_ = true;
        writer_ = std::thread(&GLRecorder::writerLoop, this);
        return true;
    }

    // Call once per frame, after rendering and before swapping buffers.
    // Reads from the currently bound READ framebuffer (the back buffer by
    // default). If you render to an FBO, bind it as GL_READ_FRAMEBUFFER first.
    void capture()
    {
        if (!running_)
            return;

        // 1) Start an async GPU->PBO transfer. With a PBO bound, glReadPixels
        //    returns immediately and the last argument is a buffer offset.
        glBindBuffer(GL_PIXEL_PACK_BUFFER, pbos_[issued_ % kNumPBOs]);
        glReadPixels(0, 0, width_, height_, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
        ++issued_;

        // 2) Map the OLDEST pending PBO (issued kNumPBOs-1 frames ago); by now
        //    the transfer has almost certainly finished, so mapping won't stall.
        if (issued_ - read_ >= kNumPBOs)
        {
            consume(read_ % kNumPBOs);
            ++read_;
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    }

    // Flushes pending frames, finalizes the file. Needs the GL context current.
    void stop()
    {
        if (!running_)
            return;

        // Drain frames still sitting in the PBO ring, oldest first.
        while (read_ < issued_)
        {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pbos_[read_ % kNumPBOs]);
            consume(read_ % kNumPBOs, /*alreadyBound=*/true);
            ++read_;
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        glDeleteBuffers(kNumPBOs, pbos_);

        {
            std::lock_guard<std::mutex> lk(mtx_);
            done_ = true;
        }
        cvData_.notify_all();
        if (writer_.joinable())
            writer_.join();

        pclose(pipe_); // waits for ffmpeg to finish writing the file
        pipe_ = nullptr;
        running_ = false;
    }

    bool isRecording() const { return running_; }

private:
    static constexpr int kNumPBOs = 3;      // ring size (2-4 is typical)
    static constexpr size_t kMaxQueued = 8; // frames buffered for the writer

    // Maps the given PBO, copies pixels into a pooled buffer, hands it to the
    // writer thread. The copy is a fast memcpy; the slow pipe write happens
    // on the writer thread so the render loop isn't blocked by FFmpeg.
    void consume(int idx, bool alreadyBound = false)
    {
        if (!alreadyBound)
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pbos_[idx]);

        void *src = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0,
                                     static_cast<GLsizeiptr>(frameBytes_),
                                     GL_MAP_READ_BIT);
        if (!src)
            return;

        std::vector<uint8_t> buf;
        {
            std::unique_lock<std::mutex> lk(mtx_);
            // Back-pressure: block if FFmpeg can't keep up. For a live app
            // you may prefer to drop the frame here instead of waiting.
            cvSpace_.wait(lk, [&]
                          { return queue_.size() < kMaxQueued; });
            if (!pool_.empty())
            {
                buf = std::move(pool_.back());
                pool_.pop_back();
            }
        }
        buf.resize(frameBytes_);
        std::memcpy(buf.data(), src, frameBytes_);
        glUnmapBuffer(GL_PIXEL_PACK_BUFFER);

        {
            std::lock_guard<std::mutex> lk(mtx_);
            queue_.push_back(std::move(buf));
        }
        cvData_.notify_one();
    }

    void writerLoop()
    {
        for (;;)
        {
            std::vector<uint8_t> frame;
            {
                std::unique_lock<std::mutex> lk(mtx_);
                cvData_.wait(lk, [&]
                             { return !queue_.empty() || done_; });
                if (queue_.empty())
                    break; // done_ and nothing left
                frame = std::move(queue_.front());
                queue_.pop_front();
            }
            cvSpace_.notify_one();

            fwrite(frame.data(), 1, frame.size(), pipe_);

            std::lock_guard<std::mutex> lk(mtx_);
            pool_.push_back(std::move(frame)); // recycle allocation
        }
        fflush(pipe_);
    }

    int width_ = 0, height_ = 0;
    size_t frameBytes_ = 0;

    GLuint pbos_[kNumPBOs] = {};
    uint64_t issued_ = 0, read_ = 0;

    FILE *pipe_ = nullptr;
    bool running_ = false;

    std::thread writer_;
    std::mutex mtx_;
    std::condition_variable cvData_, cvSpace_;
    std::deque<std::vector<uint8_t>> queue_;
    std::vector<std::vector<uint8_t>> pool_;
    bool done_ = false;
};
