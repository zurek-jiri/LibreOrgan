// EngineRetune.h - included at the END of SamplerEngine.cpp (it uses the engine's own copy builder).
//
// 0.9.168: the sample folders of the loaded organ retuned on the disk (LibreOrgan.exe --retune "<configuration>",
// --retune-write to really write). The user's rules (14 Dec 2026):
//   * the target is what "Equal at 440 Hz" plays with the selected temperament: file number + the pure harmonic of
//     the rank (a Terz stays pure), a celeste with its undulation, plus a tenth of a cent (a smpl fraction of
//     exactly 0 is garbled by some programs);
//   * small shifts are plain resampling; the loops are NOT searched anew: their points go along and their LENGTH
//     is made a whole number of frames again - the true period of every loop is measured to a fraction of a frame
//     and the half frame the rounding would leave is taken out by letting the ratio differ by a hair inside the
//     loop (hundredths of a cent). Measured on his files before: today's loops are whole-frame snaps, half a frame
//     costs 9-11 dB of seam error on bright stops;
//   * a release takes the ratio of its attack (the file of the same name), an over is repaired (the take and its
//     releases together), never left;
//   * the pipes the organ fills from their neighbours (the division's compass; a pipe switched off in the voicing
//     is not filled) are built by the engine's own copy builder from the RETUNED files and written as
//     "<number>-<note><suffix>_fill.wav"; their loops are their source's, made exact the same way;
//   * a tone without a loop stays without one and is listed.
// The loop convention is the engine's and his files': the period is end - start (frame "end" sounds like "start").

namespace
{
namespace retune
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kBand = 0.9677;        // the pass band of the kernel: its stop band begins at the Nyquist frequency
    inline double nanValue() noexcept { return std::numeric_limits<double>::quiet_NaN(); }
    inline double toDb(double ratio) noexcept { return ratio > 1.0e-12 ? 20.0 * std::log10(ratio) : -240.0; }

    struct Loop { int64_t start = 0, end = 0; uint32_t id = 0, type = 0, fraction = 0, playCount = 0; };
    struct Chunk { juce::String id; std::vector<uint8_t> data; };
    struct Wav
    {
        double sampleRate = 48000.0;
        int bits = 24, channels = 1, bytesPerSample = 3;
        bool isFloat = false;
        int64_t frames = 0;
        std::vector<std::vector<double>> x;
        bool hasSmpl = false;
        uint32_t head[9]{};                 // manufacturer, product, period, unity note, fraction, SMPTE format, SMPTE offset, loops, sampler data
        std::vector<Loop> loops;
        std::vector<std::array<uint32_t, 6>> cues;   // name, position, chunk id, chunk start, block start, sample offset
        std::vector<Chunk> others;          // carried over as they are
        double pitch() const noexcept { return hasSmpl ? (double)head[3] + (double)head[4] / 4294967296.0 : nanValue(); }
        void setPitch(double semitones) noexcept
        {
            semitones = juce::jlimit(0.0, 127.999, semitones);
            double note = std::floor(semitones);
            double fraction = std::round((semitones - note) * 4294967296.0);
            if (fraction >= 4294967296.0) { fraction = 0.0; note += 1.0; }
            head[3] = (uint32_t)note;
            head[4] = (uint32_t)fraction;
            hasSmpl = true;
        }
        double peak() const noexcept
        {
            double p = 0.0;
            for (const auto& channel : x) for (const double v : channel) p = std::max(p, std::abs(v));
            return p;
        }
        void scale(double gain) noexcept { for (auto& channel : x) for (double& v : channel) v *= gain; }
    };

    inline uint32_t u32(const uint8_t* p) noexcept { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
    inline uint16_t u16(const uint8_t* p) noexcept { return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8)); }
    inline void put32(std::vector<uint8_t>& out, uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back((uint8_t)(v >> (8 * i))); }
    inline void put16(std::vector<uint8_t>& out, uint16_t v) { out.push_back((uint8_t)v); out.push_back((uint8_t)(v >> 8)); }
    inline void putId(std::vector<uint8_t>& out, const char* id) { for (int i = 0; i < 4; ++i) out.push_back((uint8_t)id[i]); }

    bool readWav(const juce::File& file, Wav& w, juce::String& error)
    {
        juce::MemoryBlock block;
        if (!file.loadFileAsData(block) || block.getSize() < 44) { error = "cannot be read"; return false; }
        const auto* raw = (const uint8_t*)block.getData();
        const size_t size = block.getSize();
        if (std::memcmp(raw, "RIFF", 4) != 0 || std::memcmp(raw + 8, "WAVE", 4) != 0) { error = "not a RIFF WAVE file"; return false; }
        int tag = 0, blockAlign = 0;
        const uint8_t* data = nullptr;
        size_t dataSize = 0;
        bool fmt = false;
        for (size_t pos = 12; pos + 8 <= size;)
        {
            const uint8_t* id = raw + pos;
            size_t chunk = u32(raw + pos + 4);
            const uint8_t* body = raw + pos + 8;
            if (pos + 8 + chunk > size) chunk = size - pos - 8;
            if (std::memcmp(id, "fmt ", 4) == 0 && chunk >= 16)
            {
                tag = u16(body);
                w.channels = u16(body + 2);
                w.sampleRate = (double)u32(body + 4);
                blockAlign = u16(body + 12);
                w.bits = u16(body + 14);
                if (tag == 0xfffe && chunk >= 26) tag = u16(body + 24);
                fmt = true;
            }
            else if (std::memcmp(id, "data", 4) == 0) { data = body; dataSize = chunk; }
            else if (std::memcmp(id, "smpl", 4) == 0 && chunk >= 36)
            {
                for (int i = 0; i < 9; ++i) w.head[i] = u32(body + 4 * i);
                w.hasSmpl = true;
                for (uint32_t i = 0; i < w.head[7] && 36 + (size_t)(i + 1) * 24 <= chunk; ++i)
                {
                    const uint8_t* l = body + 36 + (size_t)i * 24;
                    w.loops.push_back({ (int64_t)u32(l + 8), (int64_t)u32(l + 12), u32(l), u32(l + 4), u32(l + 16), u32(l + 20) });
                }
            }
            else if (std::memcmp(id, "cue ", 4) == 0 && chunk >= 4)
            {
                const uint32_t count = u32(body);
                for (uint32_t i = 0; i < count && 4 + (size_t)(i + 1) * 24 <= chunk; ++i)
                {
                    std::array<uint32_t, 6> cue{};
                    for (int k = 0; k < 6; ++k) cue[(size_t)k] = u32(body + 4 + (size_t)i * 24 + 4 * (size_t)k);
                    w.cues.push_back(cue);
                }
            }
            else if (std::memcmp(id, "junk", 4) != 0 && std::memcmp(id, "JUNK", 4) != 0 && std::memcmp(id, "PAD ", 4) != 0
                     && std::memcmp(id, "fact", 4) != 0 && std::memcmp(id, "fmt ", 4) != 0)
            {
                Chunk c;
                c.id = juce::String::fromUTF8((const char*)id, 4);
                c.data.assign(body, body + chunk);
                w.others.push_back(std::move(c));
            }
            pos += 8 + chunk + (chunk & 1);
        }
        if (!fmt || data == nullptr || w.channels < 1 || w.channels > 8 || blockAlign < w.channels) { error = "no usable fmt / data chunk"; return false; }
        w.isFloat = tag == 3;
        if (tag != 1 && tag != 3) { error = "neither PCM nor float (format tag " + juce::String(tag) + ")"; return false; }
        w.bytesPerSample = blockAlign / w.channels;
        if (w.bytesPerSample < 1 || w.bytesPerSample > 8 || (w.isFloat && w.bytesPerSample != 4 && w.bytesPerSample != 8)) { error = "sample width not supported"; return false; }
        w.frames = (int64_t)(dataSize / (size_t)blockAlign);
        w.x.assign((size_t)w.channels, std::vector<double>((size_t)w.frames));
        const int bytes = w.bytesPerSample;
        const double full = std::ldexp(1.0, 8 * bytes - 1);
        for (int64_t i = 0; i < w.frames; ++i)
            for (int ch = 0; ch < w.channels; ++ch)
            {
                const uint8_t* p = data + (size_t)i * (size_t)blockAlign + (size_t)ch * (size_t)bytes;
                double v;
                if (w.isFloat)
                {
                    if (bytes == 4) { float f; std::memcpy(&f, p, 4); v = (double)f; }
                    else { std::memcpy(&v, p, 8); }
                }
                else if (bytes == 1) v = ((double)p[0] - 128.0) / 128.0;
                else
                {
                    int64_t n = 0;
                    for (int b = 0; b < bytes; ++b) n |= (int64_t)p[b] << (8 * b);
                    if ((p[bytes - 1] & 0x80) != 0) n -= (int64_t)1 << (8 * bytes);
                    v = (double)n / full;
                }
                w.x[(size_t)ch][(size_t)i] = v;
            }
        return true;
    }

    // The file as bytes: fmt, the carried chunks, data, smpl (pitch and loops), cue. Same width and kind as read.
    std::vector<uint8_t> wavBytes(const Wav& w)
    {
        std::vector<uint8_t> out;
        const int bytes = w.bytesPerSample;
        const size_t dataSize = (size_t)w.frames * (size_t)w.channels * (size_t)bytes;
        out.reserve(dataSize + 512);
        putId(out, "RIFF"); put32(out, 0); putId(out, "WAVE");
        putId(out, "fmt "); put32(out, w.isFloat ? 18u : 16u);
        put16(out, (uint16_t)(w.isFloat ? 3 : 1)); put16(out, (uint16_t)w.channels);
        put32(out, (uint32_t)std::llround(w.sampleRate));
        put32(out, (uint32_t)(std::llround(w.sampleRate) * w.channels * bytes));
        put16(out, (uint16_t)(w.channels * bytes)); put16(out, (uint16_t)w.bits);
        if (w.isFloat)
        {
            put16(out, 0);
            putId(out, "fact"); put32(out, 4); put32(out, (uint32_t)w.frames);
        }
        putId(out, "data"); put32(out, (uint32_t)dataSize);
        const size_t at = out.size();
        out.resize(at + dataSize);
        uint8_t* p = out.data() + at;
        const double full = std::ldexp(1.0, 8 * bytes - 1);
        for (int64_t i = 0; i < w.frames; ++i)
            for (int ch = 0; ch < w.channels; ++ch)
            {
                const double v = w.x[(size_t)ch][(size_t)i];
                if (w.isFloat)
                {
                    if (bytes == 4) { const float f = (float)v; std::memcpy(p, &f, 4); }
                    else std::memcpy(p, &v, 8);
                }
                else if (bytes == 1) p[0] = (uint8_t)juce::jlimit(0.0, 255.0, std::round(v * 128.0 + 128.0));
                else
                {
                    const int64_t n = (int64_t)juce::jlimit(-full, full - 1.0, std::round(v * full));
                    for (int b = 0; b < bytes; ++b) p[b] = (uint8_t)((uint64_t)n >> (8 * b));
                }
                p += bytes;
            }
        if ((dataSize & 1) != 0) out.push_back(0);
        for (const auto& chunk : w.others)
        {
            const auto id = chunk.id.paddedRight(' ', 4);
            for (int i = 0; i < 4; ++i) out.push_back((uint8_t)id[i]);
            put32(out, (uint32_t)chunk.data.size());
            out.insert(out.end(), chunk.data.begin(), chunk.data.end());
            if ((chunk.data.size() & 1) != 0) out.push_back(0);
        }
        if (w.hasSmpl)
        {
            putId(out, "smpl"); put32(out, 36u + 24u * (uint32_t)w.loops.size());
            uint32_t head[9];
            std::memcpy(head, w.head, sizeof(head));
            if (head[2] == 0) head[2] = (uint32_t)std::llround(1.0e9 / juce::jmax(1.0, w.sampleRate));
            head[7] = (uint32_t)w.loops.size();
            for (int i = 0; i < 9; ++i) put32(out, head[i]);
            for (size_t i = 0; i < w.loops.size(); ++i)
            {
                const auto& l = w.loops[i];
                put32(out, l.id); put32(out, l.type); put32(out, (uint32_t)l.start); put32(out, (uint32_t)l.end); put32(out, l.fraction); put32(out, l.playCount);
            }
        }
        if (!w.cues.empty())
        {
            putId(out, "cue "); put32(out, 4u + 24u * (uint32_t)w.cues.size());
            put32(out, (uint32_t)w.cues.size());
            for (const auto& cue : w.cues) for (const uint32_t v : cue) put32(out, v);
        }
        const uint32_t riff = (uint32_t)(out.size() - 8);
        for (int i = 0; i < 4; ++i) out[4 + (size_t)i] = (uint8_t)(riff >> (8 * i));
        return out;
    }

    bool writeWav(const juce::File& file, const Wav& w, juce::String& error)
    {
        const auto bytes = wavBytes(w);
        const auto temp = file.getSiblingFile(file.getFileName() + ".retune-tmp");
        temp.deleteFile();
        if (!temp.replaceWithData(bytes.data(), bytes.size())) { error = "cannot write " + temp.getFullPathName(); return false; }
        if (file.existsAsFile() ? temp.replaceFileIn(file) : temp.moveFileTo(file)) return true;
        error = "cannot put the new file in the place of " + file.getFullPathName();
        temp.deleteFile();
        return false;
    }

    //==========================================================================
    // The resampling kernel: a sinc of 128 zero crossings a side under a Kaiser window (beta 13, about 126 dB),
    // evaluated in double precision at the exact position (no table of phases) - offline, time is no matter.
    struct Kaiser
    {
        static constexpr int zeros = 128;
        static constexpr int points = 1 << 15;
        std::vector<double> table;
        static double bessel0(double v) noexcept
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 200; ++k)
            {
                const double q = v / (2.0 * k);
                term *= q * q;
                sum += term;
                if (term < 1.0e-18 * sum) break;
            }
            return sum;
        }
        Kaiser()
        {
            const double beta = 13.0, norm = bessel0(beta);
            table.resize((size_t)points + 2);
            for (int i = 0; i <= points + 1; ++i)
            {
                const double p = std::min(1.0, (double)i / (double)points);
                table[(size_t)i] = bessel0(beta * std::sqrt(std::max(0.0, 1.0 - p * p))) / norm;
            }
        }
        double at(double p) const noexcept
        {
            const double position = p * (double)points;
            const int i = (int)position;
            return table[(size_t)i] + (table[(size_t)i + 1] - table[(size_t)i]) * (position - (double)i);
        }
    };
    const Kaiser& kaiser() { static const Kaiser k; return k; }

    // The value of x (frames long) at the position t, band-limited to 'band' of the Nyquist frequency.
    double valueAt(const double* x, int64_t frames, double t, double band) noexcept
    {
        const auto& window = kaiser();
        const double half = (double)Kaiser::zeros / band;
        int64_t first = (int64_t)std::ceil(t - half), last = (int64_t)std::floor(t + half);
        const bool whole = first >= 0 && last <= frames - 1;
        if (first < 0) first = 0;
        if (last > frames - 1) last = frames - 1;
        if (last < first) return 0.0;
        // sin(pi band (t - k)) at the first frame, turned by -pi band for every next one.
        const double step = kPi * band;
        double u = t - (double)first;
        double s = std::sin(step * u), c = std::cos(step * u);
        const double cs = std::cos(step), sn = std::sin(step), invHalf = 1.0 / half;
        double sum = 0.0, weight = 0.0;
        for (int64_t k = first; k <= last; ++k)
        {
            const double distance = std::abs(u);
            const double p = distance * invHalf;
            if (p < 1.0)
            {
                const double h = (distance < 1.0e-9 ? band : s / (kPi * u)) * window.at(p);
                sum += x[k] * h;
                weight += h;
            }
            const double turned = s * cs - c * sn;
            c = c * cs + s * sn;
            s = turned;
            u -= 1.0;
        }
        return whole && weight > 0.5 ? sum / weight : sum;   // the gain of a constant is exactly one
    }

    //==========================================================================
    // The seam of a loop: how far the sound one period later is from the sound here, around the loop's start
    // (RMS of the difference against the RMS of the sound, over -W .. W frames, every channel).
    double seamAt(const Wav& w, int64_t start, double period, int window)
    {
        if (window < 8 || start - window < 0) return nanValue();
        const bool wholeFrames = std::abs(period - std::round(period)) < 1.0e-9;
        const int64_t lag = (int64_t)std::llround(period);
        if (start + window + (int64_t)std::ceil(period) + 1 > w.frames) return nanValue();
        double difference = 0.0, reference = 0.0;
        for (const auto& channel : w.x)
        {
            const double* x = channel.data();
            for (int j = -window; j < window; ++j)
            {
                const double a = x[start + j];
                const double b = wholeFrames ? x[start + j + lag] : valueAt(x, w.frames, (double)(start + j) + period, kBand);
                difference += (a - b) * (a - b);
                reference += a * a;
            }
        }
        if (reference <= 1.0e-18) return nanValue();
        return std::sqrt(difference / reference);
    }

    struct Fit
    {
        Loop loop;                       // as in the file
        double period = 0.0;             // the true period in frames (a fraction of a frame counted)
        double seamBefore = nanValue(), seamBest = nanValue(), seamAfter = nanValue();   // dB
        int measured = 0;                // 0 measured, 1 the file's own length kept (no better one near), 2 could not be measured
        bool exact = false, lost = false;
        int64_t newStart = 0, newLength = 0, wholeLength = 0;
        double cents = 0.0;              // the largest pitch deviation the correction asks inside this loop
    };

    Fit fitLoop(const Wav& w, const Loop& loop, double pitchHz)
    {
        Fit fit;
        fit.loop = loop;
        fit.period = (double)(loop.end - loop.start);
        fit.measured = 2;
        if (loop.end - loop.start < 16 || loop.start < 1 || loop.end >= w.frames) return fit;
        const double pipePeriod = pitchHz > 1.0 ? w.sampleRate / pitchHz : 0.0;
        // A little over half a period of the pipe to each side: one whole period is seen (a minimum lies inside
        // even for a pipe of 12 kHz, 4 frames a period), a deep pipe's loop never moves by a period (16 frames at most).
        const int reach = juce::jlimit(3, 16, (int)std::ceil(0.55 * pipePeriod) + 1);
        const int window = (int)juce::jmin<int64_t>(2048, loop.start, w.frames - (loop.end + reach + 2));
        if (window < 128) return fit;
        std::vector<double> error((size_t)(2 * reach + 1));
        int best = 0;
        for (int k = -reach; k <= reach; ++k)
        {
            error[(size_t)(k + reach)] = seamAt(w, loop.start, fit.period + k, window);
            if (std::isnan(error[(size_t)(k + reach)])) return fit;
            if (error[(size_t)(k + reach)] < error[(size_t)(best + reach)]) best = k;
        }
        fit.seamBefore = fit.seamBest = toDb(error[(size_t)reach]);
        fit.measured = 1;
        if (best == -reach || best == reach) return fit;            // no minimum near: the file's length stands
        const double y0 = error[(size_t)(best - 1 + reach)], y1 = error[(size_t)(best + reach)], y2 = error[(size_t)(best + 1 + reach)];
        const double bend = y0 * y0 - 2.0 * y1 * y1 + y2 * y2;
        double eta = bend > 1.0e-30 ? juce::jlimit(-0.5, 0.5, 0.5 * (y0 * y0 - y2 * y2) / bend) : 0.0;
        // The fraction refined on the sound itself (the three whole lags only point at it).
        const double step = 0.2;
        const double a = seamAt(w, loop.start, fit.period + best + eta - step, window);
        double b = seamAt(w, loop.start, fit.period + best + eta, window);
        const double c = seamAt(w, loop.start, fit.period + best + eta + step, window);
        if (!std::isnan(a) && !std::isnan(b) && !std::isnan(c))
        {
            const double bend2 = a * a - 2.0 * b * b + c * c;
            if (bend2 > 1.0e-30)
            {
                const double refined = eta + juce::jlimit(-step, step, 0.5 * step * (a * a - c * c) / bend2);
                const double value = seamAt(w, loop.start, fit.period + best + refined, window);
                if (!std::isnan(value) && value < b) { eta = refined; b = value; }
            }
        }
        else b = y1;
        if (std::isnan(b) || b > y1) { eta = 0.0; b = y1; }        // no fraction beat the whole lag
        if (best != 0 && toDb(error[(size_t)reach]) - toDb(b) < 1.0) return fit;   // another length, no real gain: left
        fit.period = fit.period + best + eta;
        fit.seamBest = toDb(b);
        fit.measured = 0;
        return fit;
    }

    // Where every input frame goes: the output position of the input time t is t / ratio plus a displacement that is
    // linear between the loops' points and makes every loop's length a whole number of output frames.
    struct Map
    {
        std::vector<double> t, o, rate;      // the knots (input time), their output positions, output frames per input frame after each knot
        int64_t outFrames = 0;
        double worstCents = 0.0;
        double out(double time) const noexcept
        {
            size_t k = 0;
            while (k + 2 < t.size() && time >= t[k + 1]) ++k;
            return o[k] + (time - t[k]) * rate[k];
        }
    };

    bool solve(std::vector<double>& g, std::vector<double>& c, int n)
    {
        for (int column = 0; column < n; ++column)
        {
            int pivot = column;
            for (int row = column + 1; row < n; ++row)
                if (std::abs(g[(size_t)(row * n + column)]) > std::abs(g[(size_t)(pivot * n + column)])) pivot = row;
            if (std::abs(g[(size_t)(pivot * n + column)]) < 1.0e-12) return false;
            if (pivot != column)
            {
                for (int k = 0; k < n; ++k) std::swap(g[(size_t)(pivot * n + k)], g[(size_t)(column * n + k)]);
                std::swap(c[(size_t)pivot], c[(size_t)column]);
            }
            for (int row = column + 1; row < n; ++row)
            {
                const double factor = g[(size_t)(row * n + column)] / g[(size_t)(column * n + column)];
                for (int k = column; k < n; ++k) g[(size_t)(row * n + k)] -= factor * g[(size_t)(column * n + k)];
                c[(size_t)row] -= factor * c[(size_t)column];
            }
        }
        for (int row = n - 1; row >= 0; --row)
        {
            double value = c[(size_t)row];
            for (int k = row + 1; k < n; ++k) value -= g[(size_t)(row * n + k)] * c[(size_t)k];
            c[(size_t)row] = value / g[(size_t)(row * n + row)];
        }
        return true;
    }

    Map buildMap(int64_t frames, double ratio, std::vector<Fit>& fits, double limitCents)
    {
        std::vector<int> active;
        for (int i = 0; i < (int)fits.size(); ++i)
        {
            fits[(size_t)i].exact = false;
            const auto& f = fits[(size_t)i];
            if (f.period >= 16.0 && f.loop.start >= 1 && (double)f.loop.start + f.period <= (double)frames) active.push_back(i);
        }
        Map map;
        for (;;)
        {
            std::vector<double> t{ 0.0, (double)frames };
            for (const int i : active) { t.push_back((double)fits[(size_t)i].loop.start); t.push_back((double)fits[(size_t)i].loop.start + fits[(size_t)i].period); }
            std::sort(t.begin(), t.end());
            std::vector<double> knots;
            for (const double v : t) if (knots.empty() || v - knots.back() > 1.0e-6) knots.push_back(v);
            if (knots.size() < 2) knots = { 0.0, (double)juce::jmax<int64_t>(1, frames) };
            const size_t segments = knots.size() - 1;
            std::vector<double> slope(segments, 0.0);
            const int n = (int)active.size();
            std::vector<double> lambda((size_t)n, 0.0);
            bool solved = true;
            if (n > 0)
            {
                // The frames two loops share, and the stretches each loop lies over.
                std::vector<double> g((size_t)(n * n), 0.0), wanted((size_t)n);
                std::vector<std::vector<char>> covers((size_t)n, std::vector<char>(segments, 0));
                double trace = 0.0;
                for (int a = 0; a < n; ++a)
                {
                    const auto& fa = fits[(size_t)active[(size_t)a]];
                    const double sa = (double)fa.loop.start, ea = sa + fa.period;
                    wanted[(size_t)a] = fa.period / ratio;
                    for (int b = 0; b < n; ++b)
                    {
                        const auto& fb = fits[(size_t)active[(size_t)b]];
                        const double sb = (double)fb.loop.start, eb = sb + fb.period;
                        g[(size_t)(a * n + b)] = std::max(0.0, std::min(ea, eb) - std::max(sa, sb));
                    }
                    trace += g[(size_t)(a * n + a)];
                    for (size_t k = 0; k < segments; ++k)
                    {
                        const double middle = 0.5 * (knots[k] + knots[k + 1]);
                        covers[(size_t)a][k] = middle > sa && middle < ea ? 1 : 0;
                    }
                }
                for (int a = 0; a < n; ++a) g[(size_t)(a * n + a)] += 1.0e-9 * trace / (double)n;   // two loops over the same stretch
                std::vector<double> inverse((size_t)(n * n), 0.0);
                for (int column = 0; column < n && solved; ++column)
                {
                    auto copy = g;
                    std::vector<double> unit((size_t)n, 0.0);
                    unit[(size_t)column] = 1.0;
                    solved = solve(copy, unit, n);
                    for (int row = 0; row < n; ++row) inverse[(size_t)(row * n + column)] = unit[(size_t)row];
                }
                if (solved)
                {
                    // Every loop may take the whole number of frames below or above its length. Of all the choices
                    // the one that asks the least of the pitch anywhere is taken: two loops over one stretch that
                    // would pull against each other by half a frame pull together by the other choice (the first
                    // version always took the nearest number: 48 of 1801 loops of the test asked for more than
                    // 0.05 cent and were rounded plainly, some seams 7-11 dB worse).
                    const int choices = std::min(n, 10);
                    double leastWorst = 1.0e300;
                    std::vector<double> c((size_t)n), trial((size_t)n);
                    for (uint32_t mask = 0; mask < (1u << choices); ++mask)
                    {
                        for (int a = 0; a < n; ++a)
                        {
                            const double length = a < choices ? std::floor(wanted[(size_t)a]) + (double)((mask >> a) & 1u) : std::round(wanted[(size_t)a]);
                            c[(size_t)a] = length - wanted[(size_t)a];
                        }
                        for (int a = 0; a < n; ++a)
                        {
                            double value = 0.0;
                            for (int b = 0; b < n; ++b) value += inverse[(size_t)(a * n + b)] * c[(size_t)b];
                            trial[(size_t)a] = value;
                        }
                        double worstHere = 0.0;
                        for (size_t k = 0; k < segments; ++k)
                        {
                            double s = 0.0;
                            for (int a = 0; a < n; ++a) if (covers[(size_t)a][k]) s += trial[(size_t)a];
                            worstHere = std::max(worstHere, std::abs(s));
                        }
                        if (worstHere < leastWorst - 1.0e-15)
                        {
                            leastWorst = worstHere;
                            lambda = trial;
                            for (int a = 0; a < n; ++a) fits[(size_t)active[(size_t)a]].wholeLength = (int64_t)std::llround(wanted[(size_t)a] + c[(size_t)a]);
                        }
                    }
                    for (size_t k = 0; k < segments; ++k)
                        for (int a = 0; a < n; ++a)
                            if (covers[(size_t)a][k]) slope[k] += lambda[(size_t)a];
                }
            }
            double worst = 0.0;
            size_t worstSegment = 0;
            for (size_t k = 0; k < segments; ++k)
            {
                const double cents = std::abs(1200.0 * std::log2(std::max(1.0e-9, 1.0 + slope[k] * ratio)));
                if (cents > worst) { worst = cents; worstSegment = k; }
            }
            if (n > 0 && (!solved || worst > limitCents))
            {
                // The loop that asks the most of the worst stretch gives way: it is rounded plainly, the others stay exact.
                int drop = -1;
                double most = 0.0;
                const double middle = 0.5 * (knots[worstSegment] + knots[worstSegment + 1]);
                for (int a = 0; a < n; ++a)
                {
                    const auto& fa = fits[(size_t)active[(size_t)a]];
                    const bool covers = middle > (double)fa.loop.start && middle < (double)fa.loop.start + fa.period;
                    const double ask = !solved ? 1.0 / fa.period : (covers ? std::abs(lambda[(size_t)a]) : -1.0);   // unsolved: the shortest goes
                    if (drop < 0 || ask > most) { most = ask; drop = a; }
                }
                active.erase(active.begin() + drop);
                continue;
            }
            map.t = knots;
            map.o.assign(knots.size(), 0.0);
            map.rate.assign(knots.size(), 1.0 / ratio);
            for (size_t k = 0; k < segments; ++k)
            {
                map.rate[k] = 1.0 / ratio + slope[k];
                map.o[k + 1] = map.o[k] + (knots[k + 1] - knots[k]) * map.rate[k];
            }
            map.worstCents = worst;
            for (auto& f : fits)
            {
                f.cents = 0.0;
                for (size_t k = 0; k < segments; ++k)
                {
                    const double middle = 0.5 * (knots[k] + knots[k + 1]);
                    if (middle > (double)f.loop.start && middle < (double)f.loop.start + f.period)
                        f.cents = std::max(f.cents, std::abs(1200.0 * std::log2(std::max(1.0e-9, 1.0 + slope[k] * ratio))));
                }
            }
            break;
        }
        for (const int i : active) fits[(size_t)i].exact = true;
        map.outFrames = juce::jmax<int64_t>(1, (int64_t)std::llround(map.o.back()));
        for (auto& f : fits)
        {
            f.newStart = (int64_t)std::llround(map.out((double)f.loop.start));
            f.newLength = f.exact ? f.wholeLength
                                  : (int64_t)std::llround(map.out((double)f.loop.start + f.period) - map.out((double)f.loop.start));
            f.lost = f.period < 16.0 || f.newLength < 8 || f.newStart < 1 || f.newStart + f.newLength > map.outFrames - 3;
        }
        return map;
    }

    void warp(const Wav& in, const Map& map, double band, Wav& out)
    {
        out.sampleRate = in.sampleRate; out.bits = in.bits; out.channels = in.channels; out.bytesPerSample = in.bytesPerSample;
        out.isFloat = in.isFloat; out.hasSmpl = in.hasSmpl; out.others = in.others;
        std::memcpy(out.head, in.head, sizeof(out.head));
        out.frames = map.outFrames;
        out.x.assign((size_t)in.channels, std::vector<double>((size_t)map.outFrames));
        for (int ch = 0; ch < in.channels; ++ch)
        {
            const double* x = in.x[(size_t)ch].data();
            double* y = out.x[(size_t)ch].data();
            size_t k = 0;
            for (int64_t n = 0; n < map.outFrames; ++n)
            {
                while (k + 2 < map.t.size() && (double)n >= map.o[k + 1]) ++k;
                y[n] = valueAt(x, in.frames, map.t[k] + ((double)n - map.o[k]) / map.rate[k], band);
            }
        }
        out.cues = in.cues;
        for (auto& cue : out.cues)
        {
            const auto moved = (uint32_t)juce::jlimit<int64_t>(0, juce::jmax<int64_t>(0, map.outFrames - 1), (int64_t)std::llround(map.out((double)cue[5])));
            if (cue[1] == cue[5]) cue[1] = moved;
            cue[5] = moved;
        }
    }

    // The whole of one file: its loops measured, the map built, the sound resampled, the new loops checked.
    // ratio = input frames per output frame (above 1: the pitch goes up, the file gets shorter).
    // loopCents: the most a loop may ask of the pitch for its whole length (beyond it the loop is rounded plainly).
    // dropAboveDb: a loop whose seam ends above this is no loop and is left out (a built copy's loop at 12 kHz
    // whose two ends have nothing in common); NaN = every loop is kept (the user's own loops always are).
    void retuneWav(const Wav& in, double ratio, double pitchHz, bool withLoops, Wav& out, std::vector<Fit>& fits,
        double loopCents = 0.05, double dropAboveDb = std::numeric_limits<double>::quiet_NaN())
    {
        fits.clear();
        if (withLoops) for (const auto& loop : in.loops) fits.push_back(fitLoop(in, loop, pitchHz));
        const Map map = buildMap(in.frames, ratio, fits, loopCents);
        warp(in, map, kBand * std::min(1.0, 1.0 / ratio), out);
        out.loops.clear();
        for (auto& f : fits)
        {
            if (f.lost) continue;
            Loop l = f.loop;
            l.start = f.newStart;
            l.end = f.newStart + f.newLength;
            const int window = (int)juce::jmin<int64_t>(2048, l.start, out.frames - (l.end + 2));
            const double seam = seamAt(out, l.start, (double)f.newLength, window);
            f.seamAfter = std::isnan(seam) ? nanValue() : toDb(seam);
            if (!std::isnan(dropAboveDb) && !std::isnan(f.seamAfter) && f.seamAfter > dropAboveDb) { f.lost = true; continue; }
            out.loops.push_back(l);
        }
    }

    //==========================================================================
    // To the engine's Sample and back (the copy builder works on those).
    std::unique_ptr<Sample> toSample(const Wav& w, double gain, double pitchSemitones)
    {
        auto sample = std::make_unique<Sample>(w.channels, w.frames, w.sampleRate, true);
        for (int ch = 0; ch < w.channels; ++ch)
        {
            float* d = sample->writable32(ch);
            const double* x = w.x[(size_t)ch].data();
            for (int64_t i = 0; i < w.frames; ++i) d[i] = (float)(x[i] * gain);
        }
        sample->sourceSampleRate = w.sampleRate;
        sample->smplPitch = (float)pitchSemitones;
        std::vector<LoopPoints> loops;
        for (const auto& l : w.loops) loops.push_back({ l.start, l.end });
        sample->finaliseLoops(std::move(loops));
        if (sample->loops.empty()) noteHeldTone(*sample);
        return sample;
    }

    void fromSample(const Sample& s, double gain, const Wav& like, Wav& w)
    {
        w.sampleRate = s.sampleRate; w.bits = like.bits; w.bytesPerSample = like.bytesPerSample; w.isFloat = like.isFloat;
        w.channels = s.numChannels; w.frames = s.numFrames;
        w.hasSmpl = true;
        std::memcpy(w.head, like.head, sizeof(w.head));
        w.x.assign((size_t)w.channels, std::vector<double>((size_t)w.frames));
        std::vector<float> scratch;
        for (int ch = 0; ch < w.channels; ++ch)
        {
            const float* p = s.read32(ch, scratch);
            for (int64_t i = 0; i < w.frames; ++i) w.x[(size_t)ch][(size_t)i] = (double)p[i] * gain;
        }
        w.loops.clear();
        uint32_t id = 0;
        for (const auto& l : s.loops) { Loop loop; loop.start = l.start; loop.end = l.end; loop.id = id++; w.loops.push_back(loop); }
    }

    // 0.9.172 The voicing of a pipe put into its file, as the engine applies it when it plays: the level (stop volume
    // + volume per key), the treble shelf of its key (the engine's own filter), and - an attack file only - the
    // attack gain held for its time and faded back to the plain level. Returns whether anything was changed.
    bool bakeVoicing(Wav& w, const SamplerEngine::RetunePlan::Rank& r, int pipe, bool attack)
    {
        if (pipe < 0 || pipe > 127 || w.frames <= 0) return false;
        bool changed = false;
        // 0.9.173 "Attack per key" of the key, the value as set (the engine's random share of it and its repetition
        // rules cannot be in a file). Below zero the attack is CUT: the file begins that far in (never beyond its
        // half) with the "Attack cut fade-in" - first, so that the attack gain counts from the new beginning as it
        // does when the engine plays; loops and markers move with the sound.
        const auto moveMarks = [&w](int64_t by)
        {
            std::vector<Loop> kept;
            for (auto loop : w.loops) { loop.start += by; loop.end += by; if (loop.start >= 0 && loop.end <= w.frames) kept.push_back(loop); }
            w.loops = kept;
            for (auto& cue : w.cues)
            {
                const auto moved = (uint32_t)juce::jlimit<int64_t>(0, juce::jmax<int64_t>(0, w.frames - 1), (int64_t)cue[5] + by);
                if (cue[1] == cue[5]) cue[1] = moved;
                cue[5] = moved;
            }
        };
        const double attackMs = attack ? (double)r.attackKeyMs[(size_t)pipe] : 0.0;
        if (attackMs < -0.005)
        {
            int64_t cut = std::min(w.frames / 2, (int64_t)(-attackMs * 0.001 * w.sampleRate));
            // 0.9.175 "Attack cut: the cut beginning still sounds": as the engine plays it - the cut a whole number
            // of the pipe's periods (to the nearest frame), the beginning laid over the attack that follows it: a
            // third of the cut length in full, two thirds fading to nothing.
            std::vector<std::vector<double>> beginning;
            if (r.attackCutKeepsStart && cut >= 1)
            {
                const double pitch = w.pitch();
                const double hz = std::isfinite(pitch) ? 440.0 * std::pow(2.0, (pitch - 69.0) / 12.0) : 0.0;
                const double period = hz > 0.0 ? w.sampleRate / hz : 0.0;
                if (period >= 1.0) cut = std::min(w.frames / 2, (int64_t)std::llround(std::max(period, std::round((double)cut / period) * period)));
                if (cut >= 1) for (const auto& channel : w.x) beginning.emplace_back(channel.begin(), channel.begin() + (std::ptrdiff_t)cut);
            }
            if (cut >= 1)
            {
                for (auto& channel : w.x) channel.erase(channel.begin(), channel.begin() + (std::ptrdiff_t)cut);
                w.frames -= cut;
                moveMarks(-cut);
                const int64_t fade = std::min(w.frames, (int64_t)std::max(1.0, (double)r.attackCutFadeMs * 0.001 * w.sampleRate));
                for (int64_t i = 0; i < fade; ++i)
                    for (auto& channel : w.x) channel[(size_t)i] *= (double)i / (double)fade;
                if (!beginning.empty())
                {
                    const int64_t hold = cut / 3, length = std::min(cut, w.frames);
                    for (size_t ch = 0; ch < w.x.size() && ch < beginning.size(); ++ch)
                        for (int64_t i = 0; i < length; ++i)
                            w.x[ch][(size_t)i] += beginning[ch][(size_t)i] * (i < hold ? 1.0 : (double)(cut - i) / (double)std::max<int64_t>(1, cut - hold));
                }
                changed = true;
            }
        }
        const double db = (double)r.voicingDb[(size_t)pipe];
        if (std::abs(db) > 0.005) { w.scale(std::pow(10.0, db / 20.0)); changed = true; }
        const float tone = r.toneDb[(size_t)pipe];
        if (std::abs(tone) > 0.005f && w.frames < (int64_t)std::numeric_limits<int>::max())
        {
            juce::AudioBuffer<float> buffer(w.channels, (int)w.frames);
            for (int ch = 0; ch < w.channels; ++ch)
                for (int64_t i = 0; i < w.frames; ++i) buffer.setSample(ch, (int)i, (float)w.x[(size_t)ch][(size_t)i]);
            SamplerEngine::applyToneShelf(buffer, w.sampleRate, tone, r.toneStartHz[(size_t)pipe] > 1.0f ? r.toneStartHz[(size_t)pipe] : 1800.0f);
            for (int ch = 0; ch < w.channels; ++ch)
                for (int64_t i = 0; i < w.frames; ++i) w.x[(size_t)ch][(size_t)i] = (double)buffer.getSample(ch, (int)i);
            changed = true;
        }
        if (attack && std::abs(r.attackGainDb) > 0.005f && (r.attackHoldMs > 0.0f || r.attackFadeMs > 0.0f))
        {
            const double boost = std::pow(10.0, (double)r.attackGainDb / 20.0);
            const int64_t hold = (int64_t)(std::max(0.0f, r.attackHoldMs) * 0.001 * w.sampleRate), fade = (int64_t)(std::max(0.0f, r.attackFadeMs) * 0.001 * w.sampleRate);
            for (int64_t i = 0; i < std::min(w.frames, hold + fade); ++i)
            {
                const double gain = i < hold ? boost : boost + (1.0 - boost) * (double)(i - hold) / (double)std::max<int64_t>(1, fade);
                for (auto& channel : w.x) channel[(size_t)i] *= gain;
            }
            changed = true;
        }
        // 0.9.173 "Attack per key" above zero: the pipe speaks that much later - silence before the sound.
        if (attackMs > 0.005)
        {
            const int64_t wait = (int64_t)(attackMs * 0.001 * w.sampleRate);
            if (wait >= 1)
            {
                for (auto& channel : w.x) channel.insert(channel.begin(), (size_t)wait, 0.0);
                w.frames += wait;
                moveMarks(wait);
                changed = true;
            }
        }
        return changed;
    }

    double rmsOf(const Wav& w, int64_t from, int64_t to)
    {
        from = juce::jlimit<int64_t>(0, w.frames, from);
        to = juce::jlimit<int64_t>(from, w.frames, to);
        if (to <= from) return 0.0;
        double power = 0.0;
        for (const auto& channel : w.x) for (int64_t i = from; i < to; ++i) power += channel[(size_t)i] * channel[(size_t)i];
        return std::sqrt(power / (double)((to - from) * juce::jmax(1, w.channels)));
    }

    double sustainRms(const Wav& w)
    {
        if (w.loops.empty()) return rmsOf(w, w.frames * 7 / 10, w.frames);
        int64_t from = w.loops.front().start, to = 0;
        for (const auto& l : w.loops) { from = std::min(from, l.start); to = std::max(to, l.end); }
        return rmsOf(w, from, std::max(from + 1, to));
    }

    // "078-F#_a.wav" as the file of another number: "090-F#_a_fill.wav".
    juce::String fillName(const juce::String& sourceName, int number)
    {
        static const char* const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const auto stem = sourceName.upToLastOccurrenceOf(".", false, false);
        int digits = 0;
        while (digits < stem.length() && juce::CharacterFunctions::isDigit(stem[digits])) ++digits;
        auto rest = stem.substring(digits);
        if (rest.length() >= 2 && rest[0] == '-' && juce::String("ABCDEFGHabcdefgh").containsChar(rest[1]))
        {
            int token = 2;
            if (rest.length() > 2 && (rest[2] == '#' || (rest[2] == 'b' && (rest.length() == 3 || !juce::CharacterFunctions::isLetterOrDigit(rest[3]))))) ++token;
            juce::String note(names[((number % 12) + 12) % 12]);
            if (juce::CharacterFunctions::isLowerCase(rest[1])) note = note.toLowerCase();
            rest = "-" + note + rest.substring(token);
        }
        return juce::String(number).paddedLeft('0', juce::jmax(3, digits)) + rest + "_fill.wav";
    }

    juce::String csv(const juce::String& text) { return text.containsAnyOf(";\"\n") ? "\"" + text.replace("\"", "\"\"") + "\"" : text; }
    juce::String num(double value, int decimals) { return std::isnan(value) ? juce::String() : juce::String(value, decimals); }

    // What a smpl chunk can say of a pitch: MIDI note 127 and a fraction at the most. A pipe that sounds higher (the
    // top keys of a 1' rank: 13 kHz and more) gets the pitch whole octaves LOWER in its chunk - the user's order: the
    // chunk an octave low is the sign, whoever reads the file must know it (the program does: a run of files an
    // octave off their neighbours is a break of the rank for it; an export for Hauptwerk will have to say so).
    double chunkPitchOf(double pitch, int& octavesDown)
    {
        octavesDown = 0;
        while (std::isfinite(pitch) && pitch >= 127.99) { pitch -= 12.0; ++octavesDown; }
        return pitch;
    }

    struct LoopRow { juce::String folder, file, kind; int index = 0; Fit fit; };
    struct FileRow
    {
        juce::String folder, file, kind, note;
        int key = -1;
        double pitchChunk = nanValue(), pitchTaken = nanValue(), target = nanValue(), shift = nanValue(), repairedDb = 0.0;
        int64_t framesIn = 0, framesOut = 0;
        int loopsIn = 0, loopsOut = 0;
        bool moved = false;              // the sound was resampled
        bool baked = false;              // the voicing went into the file (0.9.172)
    };
    struct Kept { Wav attack; std::vector<std::pair<juce::File, Wav>> releases; double pitch = nanValue(); };
}
}

//==============================================================================
SamplerEngine::RetunePlan SamplerEngine::makeRetunePlan()
{
    RetunePlan plan;
    const juce::ScopedLock sl(controlLock);
    plan.method = transposeMethod.load(std::memory_order_relaxed);
    plan.releaseLength = (double)transposeReleaseLength.load(std::memory_order_relaxed);
    plan.attackTiming = (double)transposeAttackTiming.load(std::memory_order_relaxed);
    plan.releaseTiming = (double)transposeReleaseTiming.load(std::memory_order_relaxed);
    plan.keepLoudness = transposeKeepLoudness.load(std::memory_order_relaxed);
    plan.releaseLevelMatch = transposeReleaseLevelMatch.load(std::memory_order_relaxed);
    const auto temperament = impl->temperamentSelected;          // cents by the key's pitch class, a = 0
    const double limit = (double)gRetuneLimitCents.load(std::memory_order_relaxed);
    for (auto* stop : stops)
    {
        std::vector<Stop*> ranks{ stop };
        for (auto& rank : stop->ranks) ranks.push_back(rank.get());
        for (auto* rank : ranks)
        {
            bool any = false;
            for (const auto& variants : rank->samplesByNote) if (!variants.empty()) { any = true; break; }
            if (rank->folder == juce::File() || (!any && rank->velocityLayers.empty() && !rank->samplesUnloaded)) continue;   // a stop folder, a noise's button
            RetunePlan::Rank r;
            r.stop = rank->name.isNotEmpty() ? rank->name : stop->name;
            r.perspective = rank->perspective;
            r.folder = rank->folder;
            r.manual = stop->primaryManual;
            r.sampleOffset = rank->sampleOffset;
            r.a1Hz = (double)rank->measuredDiapasonHz;
            r.celesteBeats = rank->undulationBeats;
            r.target.fill(std::numeric_limits<double>::quiet_NaN());
            if (rank->samplesUnloaded) { r.skip = true; r.skipWhy = "its samples are not in the memory (not loaded)"; }
            else if (stop->tremmedManual >= 0) { r.skip = true; r.skipWhy = "a recording with a tremulant: left as it is"; }
            else if (!rank->folder.isDirectory()) { r.skip = true; r.skipWhy = "its folder is no folder of the disk (an archive?)"; }
            else if (!rank->tuningInfoAvailable) { r.skip = true; r.skipWhy = "its files carry no usable pitch (smpl chunks)"; }
            r.ownerStop = stop->name;
            r.attackGainDb = stop->gainDb; r.attackHoldMs = stop->attackMs; r.attackFadeMs = stop->attackFadeoutMs;
            r.attackKeyMs = stop->attackKeyMs;
            r.attackCutFadeMs = attackCutFadeMs.load(std::memory_order_relaxed);
            r.attackCutKeepsStart = attackCutKeepsStart.load(std::memory_order_relaxed);
            for (int note = 0; note < 128; ++note)
            {
                r.voicingDb[(size_t)note] = stop->db + stop->getNoteDb(note);
                r.toneDb[(size_t)note] = stop->getNoteToneDb(note);
                r.toneStartHz[(size_t)note] = toneStartHzFor(rank, note, toneStartHz.load(std::memory_order_relaxed));
                r.undulation[(size_t)note] = rank->undulationCents[(size_t)note];
                r.extra[(size_t)note] = rank->undulationCents[(size_t)note] + temperament[(size_t)(note % 12)];
                double sum = 0.0;
                int count = 0;
                for (const auto& sample : rank->samplesByNote[(size_t)note])
                    if (sample != nullptr && std::isfinite(sample->smplPitch)) { sum += (double)sample->smplPitch; ++count; }
                if (count > 0)
                {
                    // file number + the rank's pure harmonic (what computeTuning440 brings the pipe to), then the
                    // undulation and the temperament of the key
                    r.target[(size_t)note] = sum / count + (double)rank->rawTuningCents[(size_t)note] / 100.0 + (double)r.extra[(size_t)note] / 100.0;
                    if (std::abs((double)rank->rawTuningCents[(size_t)note]) > limit) r.faulty.set((size_t)note);
                }
                for (const auto& sample : rank->samplesByNote[(size_t)note])
                    if (sample != nullptr)
                        r.sounds.push_back({ sample->fileName, note, (double)sample->smplPitch, (double)sample->smplPitchInFile, (int)sample->pitchSource, 0 });
                for (size_t layer = 0; layer < rank->velocityLayers.size(); ++layer)
                    for (const auto& sample : rank->velocityLayers[layer].samplesByNote[(size_t)note])
                        if (sample != nullptr)
                            r.sounds.push_back({ sample->fileName, note, (double)sample->smplPitch, (double)sample->smplPitchInFile, (int)sample->pitchSource, (int)layer + 1 });
            }
            if (!r.skip)
                for (int pipe = 0; pipe < 128; ++pipe)
                {
                    if (!rank->isFilled(pipe) || rank->fillOffset[(size_t)pipe] == 0) continue;
                    const int source = pipe + rank->fillOffset[(size_t)pipe];
                    if (source < 0 || source > 127 || !rank->samplesByNote[(size_t)pipe].empty() || rank->samplesByNote[(size_t)source].empty()) continue;
                    r.fills.push_back({ pipe, source, juce::roundToInt(formantFollowForPipe(stop, pipe) * 100.0f) });
                }
            plan.ranks.push_back(std::move(r));
        }
    }
    return plan;
}

//==============================================================================
SamplerEngine::RetuneResult SamplerEngine::runRetune(const RetunePlan& planGiven, const RetuneOptions& options,
    const std::function<bool(double, const juce::String&)>& progress)
{
    using namespace retune;
    RetuneResult result;
    // The stops named plain: what the program took for a celeste there is left out - their pipes go to the plain
    // pitch of their keys (the name of the stop or of its folder holds the part, letters compared without case).
    RetunePlan plan = planGiven;
    for (auto& r : plan.ranks)
    {
        bool named = false;
        for (const auto& part : options.plainStops)
            if (part.trim().isNotEmpty() && (r.stop.containsIgnoreCase(part.trim()) || r.folder.getFileName().containsIgnoreCase(part.trim()))) named = true;
        if (!named || std::abs(r.celesteBeats) <= 0.001f) continue;
        for (size_t note = 0; note < 128; ++note)
        {
            if (std::isfinite(r.target[note])) r.target[note] -= (double)r.undulation[note] / 100.0;
            r.extra[note] -= r.undulation[note];
            r.undulation[note] = 0.0f;
        }
        r.celesteLeftOut = r.celesteBeats;
        r.celesteBeats = 0.0f;
    }
    juce::StringArray notes;                     // what the reader must see
    const double plus = options.plusCents / 100.0;

    // The folders, each once (two rows may play the same folder: their fills are joined).
    struct Folder { int rank = -1; std::vector<RetunePlan::Fill> fills; };
    std::vector<Folder> folders;
    {
        std::map<juce::String, int> seen;
        for (int i = 0; i < (int)plan.ranks.size(); ++i)
        {
            const auto& r = plan.ranks[(size_t)i];
            const auto key = r.folder.getFullPathName().toLowerCase();
            if (r.skip) { notes.add("Left as it is: " + r.stop + " (" + r.folder.getFullPathName() + ") - " + r.skipWhy); ++result.skipped; continue; }
            if (options.onlyUnder != juce::File() && !r.folder.isAChildOf(options.onlyUnder))
            { notes.add("Refused: " + r.folder.getFullPathName() + " lies outside " + options.onlyUnder.getFullPathName()); ++result.skipped; continue; }
            bool leave = false;
            for (const auto& part : options.leaveStops)
                if (part.trim().isNotEmpty() && (r.stop.containsIgnoreCase(part.trim()) || r.folder.getFileName().containsIgnoreCase(part.trim()))) leave = true;
            if (leave) { notes.add("Left as it is BY ORDER: " + r.stop + " (" + r.folder.getFullPathName() + ") - not retuned, not filled"); ++result.skipped; continue; }
            const auto found = seen.find(key);
            if (found == seen.end())
            {
                seen[key] = (int)folders.size();
                folders.push_back({ i, r.fills });
            }
            else
                for (const auto& fill : r.fills)
                {
                    auto& list = folders[(size_t)found->second].fills;
                    if (std::none_of(list.begin(), list.end(), [&](const RetunePlan::Fill& f) { return f.pipe == fill.pipe; })) list.push_back(fill);
                }
        }
    }
    result.folders = (int)folders.size();

    // The units of work: an attack file with the release files of its name.
    struct Unit
    {
        int folder = 0;
        juce::File attack;
        std::vector<juce::File> releases;
        int note = -1, layer = 0, source = 0;
        double pitch = nanValue(), pitchInFile = nanValue(), target = nanValue();
        bool keep = false;                       // a filled pipe is built from it
    };
    std::vector<Unit> units;
    std::vector<std::vector<juce::File>> releaseFolders(folders.size());
    for (int fi = 0; fi < (int)folders.size(); ++fi)
    {
        const auto& r = plan.ranks[(size_t)folders[(size_t)fi].rank];
        std::map<juce::String, const RetunePlan::Sound*> byName;
        for (const auto& sound : r.sounds) byName[sound.file.toLowerCase()] = &sound;
        for (const auto& child : r.folder.findChildFiles(juce::File::findDirectories, false))
            if (child.getFileName().startsWithIgnoreCase("rel") && folderHasNumberedWavFiles(child)) releaseFolders[(size_t)fi].push_back(child);
        std::set<juce::String> sources;
        for (const auto& fill : folders[(size_t)fi].fills) sources.insert(juce::String(fill.source));
        auto files = r.folder.findChildFiles(juce::File::findFiles, false, "*");
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural(b.getFileName()) < 0; });
        const int firstUnit = (int)units.size();
        for (const auto& file : files)
        {
            if (extractMidiFromFilename(file.getFileName()) < 0) continue;
            if (!file.hasFileExtension("wav"))
            {
                if (file.hasFileExtension("flac;aiff;aif")) notes.add("Left as it is: " + file.getFullPathName() + " - only WAV files are retuned");
                continue;
            }
            const auto found = byName.find(file.getFileName().toLowerCase());
            if (found == byName.end()) { notes.add("Left as it is: " + file.getFullPathName() + " - the program does not hold this file (a key off the compass?)"); continue; }
            Unit u;
            u.folder = fi; u.attack = file; u.note = found->second->note; u.layer = found->second->layer;
            u.pitch = found->second->pitch; u.pitchInFile = found->second->pitchInFile; u.source = found->second->pitchSource;
            u.target = r.target[(size_t)juce::jlimit(0, 127, u.note)];
            u.keep = u.layer == 0 && sources.count(juce::String(u.note)) > 0;
            for (const auto& rel : releaseFolders[(size_t)fi])
                if (rel.getChildFile(file.getFileName()).existsAsFile()) u.releases.push_back(rel.getChildFile(file.getFileName()));
            units.push_back(std::move(u));
        }
        // A release file without an attack of its name goes with the first attack of its number.
        for (const auto& rel : releaseFolders[(size_t)fi])
            for (const auto& file : rel.findChildFiles(juce::File::findFiles, false, "*.wav"))
            {
                const int number = extractMidiFromFilename(file.getFileName());
                if (number < 0 || r.folder.getChildFile(file.getFileName()).existsAsFile()) continue;
                bool placed = false;
                for (int ui = firstUnit; ui < (int)units.size() && !placed; ++ui)
                    if (extractMidiFromFilename(units[(size_t)ui].attack.getFileName()) == number && units[(size_t)ui].layer == 0)
                    { units[(size_t)ui].releases.push_back(file); placed = true; }
                if (!placed) notes.add("Left as it is: " + file.getFullPathName() + " - a release without an attack file of its number");
            }
    }

    struct UnitOut
    {
        bool done = false;
        juce::String error;
        std::vector<FileRow> files;
        std::vector<LoopRow> loops;
        std::shared_ptr<Kept> kept;
        juce::StringArray notes;
    };
    std::vector<UnitOut> outs(units.size());
    std::atomic<int> finished{ 0 };
    std::atomic<bool> cancel{ false };
    std::mutex progressMutex;
    juce::uint32 lastProgress = 0;
    const int total = (int)units.size() + [&] { int n = 0; for (const auto& f : folders) n += (int)f.fills.size(); return n; }();
    auto report = [&](const juce::String& what)
    {
        const int now = finished.fetch_add(1) + 1;
        std::lock_guard<std::mutex> lock(progressMutex);
        const auto ms = juce::Time::getMillisecondCounter();
        if (ms - lastProgress < 200 && now < total) return;
        lastProgress = ms;
        if (progress && !progress((double)now / (double)juce::jmax(1, total), what)) cancel.store(true);
    };
    const int threads = juce::jlimit(1, 64, juce::SystemStats::getNumCpus() - 1);
    const double overs = 0.99999, repairedPeak = 0.9886;   // an over is brought to -0.1 dBFS, the take and its releases together

    // What the files of each folder whose pitch IS known are moved by (key, cents). Two kinds of files go by them:
    // a file without a smpl chunk whose pitch the program could not measure from its sound either (it was recorded
    // with its neighbours, at the organ's pitch of that day), and a file whose chunk names another OCTAVE than its
    // neighbours' (a compound stop cut with a lower common fundamental on one key).
    std::vector<std::vector<std::pair<int, double>>> knownShifts(folders.size());
    for (const auto& u : units)
    {
        const auto& r = plan.ranks[(size_t)folders[(size_t)u.folder].rank];
        if (u.source == 3 || std::isnan(u.pitch) || std::isnan(u.target) || r.faulty.test((size_t)juce::jlimit(0, 127, u.note))) continue;
        knownShifts[(size_t)u.folder].push_back({ u.note, (u.target + plus - u.pitch) * 100.0 });
    }
    auto neighbourShift = [&](int folder, int note, double& cents)
    {
        auto around = knownShifts[(size_t)folder];
        std::sort(around.begin(), around.end(), [note](const std::pair<int, double>& a, const std::pair<int, double>& b)
            { return std::abs(a.first - note) < std::abs(b.first - note); });
        if (around.size() > 6) around.resize(6);
        while (!around.empty() && std::abs(around.back().first - note) > 12) around.pop_back();
        std::vector<double> values;
        for (const auto& a : around) values.push_back(a.second);
        std::sort(values.begin(), values.end());
        cents = values.empty() ? 0.0 : values[values.size() / 2];
        return (int)values.size();
    };

    parallelFor((int)units.size(), [&](int index, int)
    {
        if (cancel.load()) return;
        const auto& u = units[(size_t)index];
        auto& o = outs[(size_t)index];
        const auto& r = plan.ranks[(size_t)folders[(size_t)u.folder].rank];
        const auto folderName = r.folder.getFullPathName();
        try
        {
            Wav in;
            juce::String error;
            if (!readWav(u.attack, in, error)) { o.error = u.attack.getFullPathName() + ": " + error; report(u.attack.getFileName()); return; }
            FileRow row;
            row.folder = folderName; row.file = u.attack.getFileName(); row.kind = "attack"; row.key = u.note;
            row.pitchChunk = in.pitch(); row.pitchTaken = u.pitch; row.framesIn = in.frames; row.loopsIn = (int)in.loops.size();
            row.note = u.source == 1 ? "pitch taken from the sound (the smpl chunk differs)" : (u.source == 2 ? "no smpl chunk: pitch measured from the sound" : juce::String());
            if (std::isnan(u.pitch) || std::isnan(u.target))
            {
                row.note = "no pitch known for this file: left as it is";
                o.files.push_back(row); o.done = true; report(row.file); return;
            }
            double target = u.target + plus, pitchTaken = u.pitch;
            if (r.faulty.test((size_t)juce::jlimit(0, 127, u.note)))
            {
                // Its chunk names the pitch whole octaves off its neighbours' and, but for the octaves, stands where
                // they stand: the file is retuned in its OWN octave (the chunk goes on naming that octave; the program
                // goes on taking the pipe for a faulty one and replacing it at the load). Anything else stays.
                const double whole = (target - pitchTaken) * 100.0;
                const double octaves = std::round(whole / 1200.0);
                double cents = 0.0;
                const int count = neighbourShift(u.folder, u.note, cents);
                if (octaves != 0.0 && count >= 2 && std::abs(whole - 1200.0 * octaves - cents) <= 50.0)
                {
                    target -= 12.0 * octaves;
                    row.note = "its smpl chunk names the pitch " + juce::String(juce::roundToInt(std::abs(octaves))) + " octave(s) " + (octaves > 0.0 ? "under" : "over")
                        + " its neighbours': retuned in its own octave (the program goes on replacing this pipe at the load)";
                }
                else
                {
                    row.note = "beyond \"Replace pipes off by more than\": left as it is";
                    o.files.push_back(row); o.done = true; report(row.file); return;
                }
            }
            else if (u.source == 3)
            {
                // No smpl chunk and no pitch measurable from the sound: what the program holds is the file's number,
                // a guess. The file goes by what its nearest neighbours are moved by, and gets its chunk.
                double cents = 0.0;
                const int count = neighbourShift(u.folder, u.note, cents);
                if (count == 0)
                {
                    row.note = "no smpl chunk, no pitch measurable from the sound, no neighbour with a known pitch: left as it is";
                    row.pitchTaken = nanValue();
                    o.files.push_back(row); o.done = true; report(row.file); return;
                }
                pitchTaken = target - cents / 100.0;
                row.pitchTaken = pitchTaken;
                row.note = "no smpl chunk and no pitch measurable from the sound: moved as its " + juce::String(count) + " nearest neighbour(s) are (" + num(cents, 1) + " c); it gets a smpl chunk";
            }
            const double shift = (target - pitchTaken) * 100.0;
            const double ratio = std::pow(2.0, shift / 1200.0);
            row.target = target; row.shift = shift;
            // A celeste's undulation is a curve the program models anew at every load, from the beats at a1 and the
            // rank's compass: a file that carries the curve of an earlier retuning lies a little off the new one
            // (measured on the test copy: 0.4 c on Voxcoel; up to 2.3 c on Piffaro, whose compass had grown by the
            // five filled pipes) - that is the model, not a mistuning. A celeste's file within 3 cents of the
            // curve is not touched (a celeste not yet retuned stands 9-40 c off).
            const bool celeste = std::abs(r.celesteBeats) > 0.001f;
            const double still = celeste ? 3.0 : 0.02;
            const bool moves = std::abs(shift) >= still;
            row.moved = moves;
            std::vector<Fit> fits;
            Wav out;
            if (moves) retuneWav(in, ratio, 440.0 * std::pow(2.0, (pitchTaken - 69.0) / 12.0), true, out, fits, options.loopCents);
            else { out = in; row.note = row.note.isEmpty() ? juce::String("at its pitch already: the sound is not touched") : row.note; }
            out.setPitch(target);
            row.framesOut = out.frames; row.loopsOut = (int)out.loops.size();
            if (in.loops.empty()) row.note = (row.note.isEmpty() ? juce::String() : row.note + "; ") + "no loop in the file";
            int index2 = 0;
            for (const auto& fit : fits) { LoopRow l; l.folder = folderName; l.file = row.file; l.kind = "attack"; l.index = index2++; l.fit = fit; o.loops.push_back(l); }
            // Its releases, by the same ratio.
            std::vector<std::pair<juce::File, Wav>> releases;
            std::vector<FileRow> releaseRows;
            for (const auto& file : u.releases)
            {
                Wav rin;
                if (!readWav(file, rin, error)) { o.notes.add("Left as it is: " + file.getFullPathName() + " - " + error); continue; }
                FileRow rr;
                rr.folder = file.getParentDirectory().getFullPathName(); rr.file = file.getFileName(); rr.kind = "release"; rr.key = u.note;
                rr.pitchChunk = rin.pitch(); rr.framesIn = rin.frames; rr.loopsIn = (int)rin.loops.size(); rr.shift = shift; rr.moved = moves;
                Wav rout;
                std::vector<Fit> none;
                if (moves) retuneWav(rin, ratio, 0.0, false, rout, none);
                else rout = rin;
                // the attack's new pitch, and whatever its own chunk said against the attack's
                rr.target = target + (rin.hasSmpl && in.hasSmpl ? rin.pitch() - in.pitch() : 0.0);
                rout.setPitch(rr.target);
                rr.framesOut = rout.frames; rr.loopsOut = (int)rout.loops.size();
                releases.emplace_back(file, std::move(rout));
                releaseRows.push_back(rr);
            }
            // 0.9.172 The voicing into the files. The filled pipes are built from the PLAIN retuned sound (and take the
            // voicing of their own key), so that is kept aside first.
            bool baked = false;
            if (options.bake)
            {
                if (u.keep)
                {
                    o.kept = std::make_shared<Kept>();
                    o.kept->attack = out;
                    o.kept->releases = releases;
                    o.kept->pitch = moves ? target : pitchTaken;
                }
                baked = bakeVoicing(out, r, u.note, true);
                for (auto& rel : releases) baked = bakeVoicing(rel.second, r, u.note, false) || baked;
                if (baked)
                {
                    row.baked = true;
                    row.framesOut = out.frames;   // 0.9.173: a cut or a delayed attack has another length
                    for (auto& rr : releaseRows) rr.baked = true;
                    if (row.note.startsWith("at its pitch already")) row.note = "at its pitch already";
                    row.note = (row.note.isEmpty() ? juce::String() : row.note + "; ") + "voicing baked in (" + num((double)r.voicingDb[(size_t)juce::jlimit(0, 127, u.note)], 1) + " dB"
                        + (std::abs(r.toneDb[(size_t)juce::jlimit(0, 127, u.note)]) > 0.005f ? ", treble " + num((double)r.toneDb[(size_t)juce::jlimit(0, 127, u.note)], 1) + " dB" : juce::String())
                        + (std::abs(r.attackGainDb) > 0.005f ? ", attack gain " + num((double)r.attackGainDb, 1) + " dB" : juce::String())
                        + (r.attackKeyMs[(size_t)juce::jlimit(0, 127, u.note)] < -0.005f ? ", attack cut by " + num(-(double)r.attackKeyMs[(size_t)juce::jlimit(0, 127, u.note)], 0) + " ms"
                            : r.attackKeyMs[(size_t)juce::jlimit(0, 127, u.note)] > 0.005f ? ", speaks " + num((double)r.attackKeyMs[(size_t)juce::jlimit(0, 127, u.note)], 0) + " ms later" : juce::String()) + ")";
                }
            }
            double peak = out.peak();
            for (const auto& rel : releases) peak = std::max(peak, rel.second.peak());
            if ((moves || baked) && peak > overs)
            {
                const double gain = repairedPeak / peak;
                out.scale(gain);
                for (auto& rel : releases) rel.second.scale(gain);
                row.repairedDb = toDb(gain);
                for (auto& rr : releaseRows) rr.repairedDb = row.repairedDb;
            }
            if (options.write && (moves || baked))
            {
                if (!writeWav(u.attack, out, error)) { o.error = error; report(row.file); return; }
                for (const auto& rel : releases)
                    if (!writeWav(rel.first, rel.second, error)) o.notes.add("NOT WRITTEN: " + error);
            }
            else if (options.write && (!in.hasSmpl || std::abs(in.pitch() - target) * 100.0 >= still))
            {
                // only the chunk says something else than the sound: the chunk alone is written anew
                if (!writeWav(u.attack, out, error)) { o.error = error; report(row.file); return; }
                for (const auto& rel : releases)
                    if (!writeWav(rel.first, rel.second, error)) o.notes.add("NOT WRITTEN: " + error);
            }
            o.files.push_back(row);
            for (const auto& rr : releaseRows) o.files.push_back(rr);
            if (u.keep && o.kept == nullptr)
            {
                o.kept = std::make_shared<Kept>();
                o.kept->attack = std::move(out);
                o.kept->releases = std::move(releases);
                o.kept->pitch = moves ? target : pitchTaken;
            }
            o.done = true;
        }
        catch (const std::exception& e) { o.error = u.attack.getFullPathName() + ": " + e.what(); }
        catch (...) { o.error = u.attack.getFullPathName() + ": failed"; }
        report(u.attack.getFileName());
    }, threads);

    // The pipes the organ fills, built from the retuned files by the engine's own copy builder.
    struct FillTask { int folder = 0; RetunePlan::Fill fill; std::vector<int> sources; };
    std::vector<FillTask> fillTasks;
    for (int fi = 0; fi < (int)folders.size(); ++fi)
        for (const auto& fill : folders[(size_t)fi].fills)
        {
            FillTask task;
            task.folder = fi; task.fill = fill;
            for (int ui = 0; ui < (int)units.size(); ++ui)
                if (units[(size_t)ui].folder == fi && units[(size_t)ui].note == fill.source && units[(size_t)ui].layer == 0 && outs[(size_t)ui].kept != nullptr)
                    task.sources.push_back(ui);
            fillTasks.push_back(std::move(task));
        }
    std::vector<UnitOut> fillOuts(fillTasks.size());
    const int method = plan.method;
    if (!cancel.load())
        parallelFor((int)fillTasks.size(), [&](int index, int)
        {
            if (cancel.load()) return;
            const auto& task = fillTasks[(size_t)index];
            auto& o = fillOuts[(size_t)index];
            const auto& r = plan.ranks[(size_t)folders[(size_t)task.folder].rank];
            const int pipe = task.fill.pipe, source = task.fill.source, up = pipe - source;
            const int number = pipe + r.sampleOffset;
            try
            {
                if (task.sources.empty())
                {
                    o.notes.add("NOT FILLED: key " + juce::String(pipe) + " of " + r.folder.getFullPathName() + " - its source pipe " + juce::String(source) + " has no retuned file");
                    o.done = true; report("fill"); return;
                }
                for (const auto& existing : r.folder.findChildFiles(juce::File::findFiles, false, juce::String(number).paddedLeft('0', 3) + "*.wav"))
                    if (!existing.getFileNameWithoutExtension().endsWithIgnoreCase("_fill"))
                    {
                        o.notes.add("NOT FILLED: key " + juce::String(pipe) + " of " + r.folder.getFullPathName() + " - the folder holds " + existing.getFileName());
                        o.done = true; report("fill"); return;
                    }
                const float formant = method >= 1 ? (float)task.fill.formantPct / 100.0f : 1.0f;
                const double baseHz = 440.0 * std::pow(2.0, (source - 69) / 12.0);
                const double extraCents = (double)r.extra[(size_t)pipe] - (double)r.extra[(size_t)source];
                const double extraRatio = std::pow(2.0, extraCents / 1200.0);
                for (const int ui : task.sources)
                {
                    const auto& kept = *outs[(size_t)ui].kept;
                    const auto name = fillName(units[(size_t)ui].attack.getFileName(), number);
                    const double pitch = kept.pitch + (double)up + extraCents / 100.0;
                    // The builder never lets a copy stand over full scale (0.9.169: it cut it off before, and the
                    // 0.9.168 run fed it half the level to see the over - which was a burst at the copy's END, the
                    // filter's answer to a file cut in full sound; gone at its source now).
                    const auto sample = toSample(kept.attack, 1.0, kept.pitch);
                    auto copy = method == 3 ? makePitchShiftedCopy(*sample, up, plan.releaseTiming, formant, plan.keepLoudness, baseHz, false)
                                            : makeResampledPitchCopy(*sample, up, 1.0, formant, plan.keepLoudness, baseHz, false,
                                                                     method >= 1 ? method : 1, plan.attackTiming, plan.releaseTiming);
                    if (copy == nullptr) { o.notes.add("NOT FILLED: " + name + " - the copy could not be built"); continue; }
                    Wav built;
                    fromSample(*copy, 1.0, kept.attack, built);
                    std::vector<Fit> fits;
                    Wav out;
                    retuneWav(built, extraRatio, 440.0 * std::pow(2.0, (kept.pitch + up - 69.0) / 12.0), true, out, fits, options.loopCents, -6.0);
                    out.others.clear();
                    out.cues.clear();
                    int octavesDown = 0;
                    const double chunkPitch = chunkPitchOf(pitch, octavesDown);
                    out.setPitch(chunkPitch);
                    FileRow row;
                    row.folder = r.folder.getFullPathName(); row.file = name; row.kind = "fill"; row.key = pipe;
                    row.target = chunkPitch; row.shift = (double)up * 100.0 + extraCents;
                    row.framesIn = kept.attack.frames; row.framesOut = out.frames;
                    row.loopsIn = (int)kept.attack.loops.size(); row.loopsOut = (int)out.loops.size();
                    row.note = "from " + units[(size_t)ui].attack.getFileName() + (out.loops.empty() ? " - NO LOOP" : "");
                    if (octavesDown > 0)
                        row.note << "; it sounds at MIDI " << num(pitch, 2) << " (" << juce::roundToInt(440.0 * std::pow(2.0, (pitch - 69.0) / 12.0))
                                 << " Hz), above what a smpl chunk can say: the chunk names the pitch " << octavesDown << " octave(s) LOWER";
                    int li = 0;
                    for (const auto& fit : fits) { LoopRow l; l.folder = row.folder; l.file = name; l.kind = "fill"; l.index = li++; l.fit = fit; o.loops.push_back(l); }
                    std::vector<std::pair<juce::File, Wav>> releases;
                    std::vector<FileRow> releaseRows;
                    for (const auto& rel : kept.releases)
                    {
                        const auto rsample = toSample(rel.second, 1.0, kept.pitch);
                        auto rcopy = method == 3 ? makePitchShiftedCopy(*rsample, up, plan.releaseTiming, formant, plan.keepLoudness, baseHz, true)
                                                 : makeResampledPitchCopy(*rsample, up, plan.releaseLength, formant, plan.keepLoudness, baseHz, true,
                                                                          method >= 1 ? method : 1, plan.attackTiming, plan.releaseTiming);
                        if (rcopy == nullptr) continue;
                        Wav rbuilt;
                        fromSample(*rcopy, 1.0, rel.second, rbuilt);
                        rbuilt.loops.clear();
                        if (plan.releaseLevelMatch)
                        {
                            // the release's start against its attack's sustain, as in the source
                            const double window = 0.1 * rel.second.sampleRate;
                            const double sourceSustain = sustainRms(kept.attack), copySustain = sustainRms(out);
                            const double sourceStart = rmsOf(rel.second, 0, (int64_t)window), copyStart = rmsOf(rbuilt, 0, (int64_t)window);
                            if (sourceSustain > 1.0e-6 && copySustain > 1.0e-6 && sourceStart > 1.0e-6 && copyStart > 1.0e-6)
                                rbuilt.scale(juce::jlimit(0.25, 4.0, (sourceStart / sourceSustain) / (copyStart / copySustain)));
                        }
                        Wav rout;
                        std::vector<Fit> none;
                        if (std::abs(extraCents) >= 0.02) retuneWav(rbuilt, extraRatio, 0.0, false, rout, none);
                        else rout = std::move(rbuilt);
                        rout.others.clear();
                        rout.cues.clear();
                        rout.setPitch(chunkPitch + (rel.second.hasSmpl ? rel.second.pitch() - kept.pitch : 0.0));
                        FileRow rr;
                        rr.folder = rel.first.getParentDirectory().getFullPathName(); rr.file = name; rr.kind = "fill release"; rr.key = pipe;
                        rr.target = rout.pitch(); rr.shift = row.shift; rr.framesIn = rel.second.frames; rr.framesOut = rout.frames;
                        rr.note = "from " + rel.first.getFileName();
                        releases.emplace_back(rel.first.getParentDirectory().getChildFile(name), std::move(rout));
                        releaseRows.push_back(rr);
                    }
                    if (options.bake)   // 0.9.172: a filled pipe takes the voicing of its OWN key
                    {
                        bool baked = bakeVoicing(out, r, pipe, true);
                        for (auto& rel : releases) baked = bakeVoicing(rel.second, r, pipe, false) || baked;
                        if (baked)
                        {
                            row.baked = true;
                            row.framesOut = out.frames;
                            for (auto& rr : releaseRows) rr.baked = true;
                            row.note << "; voicing of its key baked in (" << num((double)r.voicingDb[(size_t)juce::jlimit(0, 127, pipe)], 1) << " dB)";
                        }
                    }
                    double peak = out.peak();
                    for (const auto& rel : releases) peak = std::max(peak, rel.second.peak());
                    if (peak > overs)
                    {
                        const double gain = repairedPeak / peak;
                        out.scale(gain);
                        for (auto& rel : releases) rel.second.scale(gain);
                        row.repairedDb = toDb(gain);
                        for (auto& rr : releaseRows) rr.repairedDb = row.repairedDb;
                    }
                    if (options.write)
                    {
                        juce::String error;
                        if (!writeWav(r.folder.getChildFile(name), out, error)) { o.notes.add("NOT WRITTEN: " + error); continue; }
                        for (const auto& rel : releases)
                            if (!writeWav(rel.first, rel.second, error)) o.notes.add("NOT WRITTEN: " + error);
                    }
                    o.files.push_back(row);
                    for (const auto& rr : releaseRows) o.files.push_back(rr);
                }
                o.done = true;
            }
            catch (const std::exception& e) { o.error = "fill of key " + juce::String(pipe) + " in " + r.folder.getFullPathName() + ": " + e.what(); }
            catch (...) { o.error = "fill of key " + juce::String(pipe) + " in " + r.folder.getFullPathName() + ": failed"; }
            report("fill");
        }, juce::jmax(1, threads / 2));
    result.cancelled = cancel.load();

    //--------------------------------------------------------------------------
    // The report.
    struct FolderSum
    {
        int attacks = 0, releases = 0, fills = 0, fillReleases = 0, unchanged = 0, loops = 0, rounded = 0, lost = 0, worse = 0, noLoop = 0, repaired = 0, left = 0;
        std::vector<double> shifts, gains;
        std::vector<int> filledKeys;
        double worstCents = 0.0;
    };
    std::map<juce::String, FolderSum> sums;
    juce::StringArray fileLines, loopLines, rounded, asked, lost, worse, repaired, withoutLoop, farMoved, otherPitch, octaveChunks;
    fileLines.add("folder;file;kind;key;pitch in the smpl chunk;pitch taken;target;shift (cents);frames before;frames after;loops before;loops after;level repaired (dB);note");
    loopLines.add("folder;file;kind;loop;start before;end before;period measured (frames);start after;end after;how;pitch deviation inside (cents);seam before (dB);seam at the true period (dB);seam after (dB)");
    auto take = [&](UnitOut& o, const juce::String& folderOfRank)
    {
        if (o.error.isNotEmpty()) { notes.add("FAILED: " + o.error); ++result.failed; }
        for (const auto& n : o.notes) notes.add(n);
        auto& sum = sums[folderOfRank];
        for (const auto& row : o.files)
        {
            fileLines.add(csv(row.folder) + ";" + csv(row.file) + ";" + row.kind + ";" + juce::String(row.key) + ";" + num(row.pitchChunk, 5) + ";" + num(row.pitchTaken, 5)
                + ";" + num(row.target, 5) + ";" + num(row.shift, 3) + ";" + juce::String(row.framesIn) + ";" + juce::String(row.framesOut) + ";" + juce::String(row.loopsIn)
                + ";" + juce::String(row.loopsOut) + ";" + (row.repairedDb != 0.0 ? num(row.repairedDb, 2) : juce::String()) + ";" + csv(row.note));
            const bool left = std::isnan(row.shift);
            if (row.kind == "attack" && !left && row.note.contains("smpl chunk")) otherPitch.add(row.folder + "\\" + row.file + ": " + row.note.upToFirstOccurrenceOf("; no loop", false, false));
            if (row.kind == "fill" && row.note.contains("octave(s) LOWER")) octaveChunks.add(row.folder + "\\" + row.file + ": chunk " + num(row.target, 3) + " - " + row.note.fromFirstOccurrenceOf("; ", false, false));
            if (row.baked) ++result.baked;
            if (row.kind == "attack")
            {
                if (left) { ++sum.left; ++result.skipped; notes.add("Left as it is: " + row.folder + "\\" + row.file + " - " + row.note); }
                else if (!row.moved) { ++sum.unchanged; ++result.unchanged; }
                else
                {
                    ++sum.attacks; ++result.attacks; sum.shifts.push_back(row.shift);
                    if (std::abs(row.shift) > 100.0) farMoved.add(row.folder + "\\" + row.file + ": " + num(row.shift, 1) + " c");
                }
                if (!left && row.loopsOut == 0) { ++sum.noLoop; ++result.withoutLoop; withoutLoop.add(row.folder + "\\" + row.file); }
            }
            else if (row.kind == "release") { if (row.moved) { ++sum.releases; ++result.releases; } }
            else if (row.kind == "fill")
            {
                ++sum.fills; ++result.fills; sum.filledKeys.push_back(row.key);
                if (row.loopsOut == 0) { ++sum.noLoop; ++result.withoutLoop; withoutLoop.add(row.folder + "\\" + row.file + " (filled; " + row.note + ")"); }
            }
            else if (row.kind == "fill release") { ++sum.fillReleases; ++result.fillReleases; }
            if (row.repairedDb != 0.0 && (row.kind == "attack" || row.kind == "fill"))
            { ++sum.repaired; ++result.repaired; repaired.add(row.folder + "\\" + row.file + ": " + num(row.repairedDb, 2) + " dB (with its releases)"); }
        }
        for (const auto& l : o.loops)
        {
            const auto& f = l.fit;
            const juce::String how = f.lost ? "LOST" : (f.exact ? (f.measured == 0 ? "exact" : "exact (the file's own length)") : "rounded");
            loopLines.add(csv(l.folder) + ";" + csv(l.file) + ";" + l.kind + ";" + juce::String(l.index + 1) + ";" + juce::String(f.loop.start) + ";" + juce::String(f.loop.end)
                + ";" + num(f.period, 3) + ";" + (f.lost ? juce::String() : juce::String(f.newStart)) + ";" + (f.lost ? juce::String() : juce::String(f.newStart + f.newLength))
                + ";" + how + ";" + num(f.cents, 4) + ";" + num(f.seamBefore, 1) + ";" + num(f.seamBest, 1) + ";" + num(f.seamAfter, 1));
            ++sum.loops; ++result.loops;
            sum.worstCents = std::max(sum.worstCents, f.cents);
            const auto where = l.folder + "\\" + l.file + " loop " + juce::String(l.index + 1);
            if (f.lost) { ++sum.lost; ++result.loopsLost; lost.add(where); }
            else if (!f.exact) { ++sum.rounded; ++result.loopsRounded; rounded.add(where); }
            else if (f.cents > 0.05) asked.add(where + ": " + num(f.cents, 3) + " c");
            if (!f.lost && !std::isnan(f.seamBefore) && !std::isnan(f.seamAfter))
            {
                sum.gains.push_back(f.seamBefore - f.seamAfter);
                if (f.seamAfter > f.seamBefore + 1.0)
                { ++sum.worse; ++result.loopsWorse; worse.add(where + ": " + num(f.seamBefore, 1) + " -> " + num(f.seamAfter, 1) + " dB"); }
            }
        }
    };
    for (size_t i = 0; i < units.size(); ++i) take(outs[i], plan.ranks[(size_t)folders[(size_t)units[i].folder].rank].folder.getFullPathName());
    for (size_t i = 0; i < fillTasks.size(); ++i) take(fillOuts[i], plan.ranks[(size_t)folders[(size_t)fillTasks[i].folder].rank].folder.getFullPathName());

    auto medianOf = [](std::vector<double> v) { if (v.empty()) return nanValue(); std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
    auto keysText = [](std::vector<int> keys)
    {
        std::sort(keys.begin(), keys.end());
        keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
        juce::String text;
        for (size_t i = 0; i < keys.size();)
        {
            size_t j = i;
            while (j + 1 < keys.size() && keys[j + 1] == keys[j] + 1) ++j;
            text << (text.isEmpty() ? "" : ", ") << keys[i];
            if (j > i) text << "-" << keys[j];
            i = j + 1;
        }
        return text;
    };
    juce::String text;
    text << "LibreOrgan Sampler " << ProjectInfo::versionString << " - sample folders retuned on the disk\n"
         << (options.write ? "WRITTEN: the files of the folders below were replaced." : "DRY RUN: everything was computed, NO file was touched.") << "\n"
         << "Organ: " << plan.organ << "\n"
         << "Target: equal temperament at a1 = 440 Hz" << (plan.temperament.isNotEmpty() && !plan.temperament.equalsIgnoreCase("Equal") ? " with the temperament " + plan.temperament : juce::String())
         << ", mutations pure above their key, plus " << num(options.plusCents, 2) << " cent\n"
         << juce::Time::getCurrentTime().toString(true, true) << (result.cancelled ? "   CANCELLED before the end" : "") << "\n\n";
    text << "Folders " << result.folders << ": " << result.attacks << " attack file(s) and " << result.releases << " release file(s) resampled, " << result.unchanged
         << " at their pitch already; " << result.fills << " file(s) of filled pipes with " << result.fillReleases << " release(s) built.\n"
         << "Loops carried over: " << result.loops << " - " << (result.loops - result.loopsRounded - result.loopsLost) << " with a whole length to the frame, "
         << result.loopsRounded << " rounded plainly, " << result.loopsLost << " lost; " << result.loopsWorse << " with a seam more than 1 dB worse than before.\n"
         << "Files without any loop: " << result.withoutLoop << ". Overs repaired: " << result.repaired << ". Left as they are: " << result.skipped << ". Failed: " << result.failed << ".\n";
    if (options.bake)
        text << "VOICING BAKED INTO THE FILES: " << result.baked << " file(s) - the stop's volume, volume and treble per key, attack gain and time, attack per key (the cut or the delay as set; a filled pipe: its own key's).\n"
             << "The configuration that was loaded keeps those values and is NOT for these files any more: use the new one written beside it (its values are at zero).\n";
    text << "\n";
    for (const auto& folder : folders)
    {
        const auto& r = plan.ranks[(size_t)folder.rank];
        const auto& sum = sums[r.folder.getFullPathName()];
        auto shifts = sum.shifts;
        std::sort(shifts.begin(), shifts.end());
        text << r.stop << (r.perspective.isNotEmpty() ? " [" + r.perspective + "]" : juce::String()) << "  -  " << r.folder.getFullPathName() << "\n"
             << "   a1 " << num(r.a1Hz, 2) << " Hz" << (std::abs(r.celesteBeats) > 0.001f ? ", CELESTE " + num((double)r.celesteBeats, 2) + " beats/s at a1 (kept in the files)"
                    : (std::abs(r.celesteLeftOut) > 0.001f ? ", PLAIN by order (the program took it for a celeste of " + num((double)r.celesteLeftOut, 2) + " beats/s at a1: left out)" : juce::String(", no celeste")))
             << "; " << sum.attacks << " attack(s), " << sum.releases << " release(s)";
        if (!shifts.empty()) text << "; shift " << num(shifts.front(), 1) << " .. " << num(shifts.back(), 1) << " c, median " << num(medianOf(shifts), 1) << " c";
        if (sum.unchanged > 0) text << "; " << sum.unchanged << " at their pitch already";
        if (sum.left > 0) text << "; " << sum.left << " LEFT AS THEY ARE";
        text << "\n   loops " << sum.loops << ": " << sum.rounded << " rounded, " << sum.lost << " lost, " << sum.worse << " worse";
        if (!sum.gains.empty()) text << "; seams better by " << num(medianOf(sum.gains), 1) << " dB in the median";
        text << "; largest pitch deviation inside a loop " << num(sum.worstCents, 3) << " c";
        if (sum.noLoop > 0) text << "; " << sum.noLoop << " file(s) WITHOUT A LOOP";
        if (sum.repaired > 0) text << "; " << sum.repaired << " over(s) repaired";
        text << "\n";
        if (sum.fills > 0) text << "   filled pipes: keys " << keysText(sum.filledKeys) << " (" << sum.fills << " file(s), " << sum.fillReleases << " release(s))\n";
    }
    auto list = [&](const juce::String& title, const juce::StringArray& lines)
    {
        if (lines.isEmpty()) return;
        text << "\n" << title << " (" << lines.size() << "):\n";
        for (const auto& line : lines) text << "   " << line << "\n";
    };
    list("Files moved by more than 100 cents (a pipe that stands a semitone off its key, or a wrong smpl chunk)", farMoved);
    list("Files whose pitch did not come plainly from their smpl chunk (each gets a new chunk that says what it sounds at now)", otherPitch);
    list("Built pipes above MIDI note 127 (the chunk names their pitch an octave lower - whoever reads them must know)", octaveChunks);
    list("Files without a loop", withoutLoop);
    list("Loops rounded plainly (the exact length would have asked more than " + num(options.loopCents, 2) + " cent of the pitch inside the loop)", rounded);
    list("Loops whose whole length asks more than 0.05 cent of the pitch inside them (short loops, or loops lying over each other; the figure is the most any stretch of the loop stands off the file's pitch)", asked);
    list("Loops lost (too short, at the file's end, or - in a built pipe - a seam above -6 dB: its two ends have nothing in common)", lost);
    list("Loops with a seam more than 1 dB worse than before", worse);
    list("Overs repaired (the take and its releases lowered together)", repaired);
    list("Notes", notes);
    result.text = text;
    if (options.reportFolder != juce::File())
    {
        options.reportFolder.createDirectory();
        options.reportFolder.getChildFile("retune.txt").replaceWithText(text, false, false, "\r\n");
        options.reportFolder.getChildFile("files.csv").replaceWithText(fileLines.joinIntoString("\r\n") + "\r\n");
        options.reportFolder.getChildFile("loops.csv").replaceWithText(loopLines.joinIntoString("\r\n") + "\r\n");
    }
    return result;
}
