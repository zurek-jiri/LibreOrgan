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
            if (r.attackCutKeepsStart && !r.attackChiffOff.test((size_t)juce::jlimit(0, 127, pipe)) && cut >= 1)   // 0.9.214: and the key's own box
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

    //==========================================================================
    // 0.9.197 THE FINE PITCH OF A HELD TONE: for a trial frequency the sound is read at a fixed number of points A
    // PERIOD (band-limited interpolation, the kernel a table), so "one period later" is a whole number of points
    // whatever the frequency; the points lie under a Hann window, their mean is taken off, and the likeness is the
    // sum of the products a lag apart over the energy. The frequency of the greatest likeness is found by steps,
    // then by a golden section search. The window is the whole held part given; a second pass compares the sound
    // with itself SEVERAL periods later (one period later a flute's likeness is nearly flat at its top: measured
    // on Leens' Burdon 16, +-1 cent between perspectives of one take; with the longer lag +-0.05).
    struct ReadKernel
    {
        static constexpr int zeros = 24, steps = 512;
        std::vector<double> table;       // sinc(d) under a Hann window, d = -zeros .. zeros in 1 / steps
        ReadKernel()
        {
            table.resize((size_t)(2 * zeros * steps + 2));
            for (size_t i = 0; i < table.size(); ++i)
            {
                const double d = (double)i / (double)steps - (double)zeros;
                const double sinc = std::abs(d) < 1.0e-12 ? 1.0 : std::sin(kPi * d) / (kPi * d);
                table[i] = std::abs(d) >= (double)zeros ? 0.0 : sinc * (0.5 + 0.5 * std::cos(kPi * d / (double)zeros));
            }
        }
    };
    const ReadKernel& readKernel() { static const ReadKernel k; return k; }

    inline double readAt(const double* x, int64_t frames, double t, const ReadKernel& kernel) noexcept
    {
        const int64_t base = (int64_t)std::floor(t);
        const double q = (t - (double)base) * (double)ReadKernel::steps;
        const int i0 = juce::jlimit(0, ReadKernel::steps - 1, (int)q);
        const double w = q - (double)i0;
        const double* table = kernel.table.data();
        double sum = 0.0;
        // the frame base + zeros lies t - k = fraction - zeros away: the table's first step; every frame before it one step on
        int64_t k = base + ReadKernel::zeros;
        for (int j = 0; j < 2 * ReadKernel::zeros; ++j, --k)
        {
            if (k < 0 || k >= frames) continue;
            const double* h = table + (size_t)(i0 + j * ReadKernel::steps);
            sum += x[k] * (h[0] + (h[1] - h[0]) * w);
        }
        return sum;
    }

    // The likeness of the sound with itself lagPeriods periods later, at the trial frequency hz.
    double periodLikeness(const double* x, int64_t frames, double sampleRate, double centre, double hz, int perPeriod, int lagPeriods,
        const std::vector<double>& window, std::vector<double>& y)
    {
        const auto& kernel = readKernel();
        const int n = (int)window.size(), lag = lagPeriods * perPeriod, all = n + lag;
        const double step = sampleRate / hz / (double)perPeriod;
        const double first = centre - 0.5 * (double)all * step;
        y.resize((size_t)all);
        double mean = 0.0;
        for (int i = 0; i < all; ++i) { y[(size_t)i] = readAt(x, frames, first + (double)i * step, kernel); mean += y[(size_t)i]; }
        mean /= (double)all;
        double ab = 0.0, aa = 0.0, bb = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double a = (y[(size_t)i] - mean) * window[(size_t)i], b = (y[(size_t)(i + lag)] - mean) * window[(size_t)i];
            ab += a * b; aa += a * a; bb += b * b;
        }
        const double energy = std::sqrt(aa * bb);
        return energy > 1.0e-30 ? ab / energy : 0.0;
    }

    template <typename Function>
    double goldenMaximum(Function&& value, double a, double c, double tolerance)
    {
        const double g = 0.6180339887498949;
        double b = c - g * (c - a), d = a + g * (c - a);
        double vb = value(b), vd = value(d);
        for (int guard = 0; guard < 200 && c - a > tolerance; ++guard)
        {
            if (vb > vd) { c = d; d = b; vd = vb; b = c - g * (c - a); vb = value(b); }
            else         { a = b; b = d; vb = vd; d = a + g * (c - a); vd = value(d); }
        }
        return 0.5 * (a + c);
    }

    struct FinePitch
    {
        double hz = nanValue(), likeness = 0.0;
        int lagPeriods = 0, periods = 0;
        bool found = false;
    };
    // The pitch of x between two frames, searched around seedHz (the pitch the program believes: within a few
    // cents; up to 60 cents off is still found).
    // 0.9.198: 'most' = the points read at the most, 'longestLag' = the periods between the two windows at the
    // most, 'seedWithin' > 0 = the seed stands within so many cents already (a harmonic cut out of the sound, its
    // seed the top of its band in the spectrum). Then ONE search: the sound against itself as many periods later
    // as leave a single top inside the reach (the likeness of a sine repeats every 1731 / periods cents) - the
    // stages from one period on are for a whole sound; the top of a single sine is flat at a few periods and the
    // noise of the band decided there.
    FinePitch finePitch(const double* x, int64_t frames, double sampleRate, double seedHz, double fromFrame, double toFrame,
                        int most = 16384, int longestLag = 64, double seedWithin = 0.0)
    {
        const bool seedIsNear = seedWithin > 0.0;
        FinePitch result;
        if (!(seedHz > 8.0) || seedHz > 0.45 * sampleRate || toFrame <= fromFrame) return result;
        // every trial frequency (down to 60 cents under the seed: periods 3.5 % longer) must stay inside the part given
        const int periodsAll = (int)std::floor((toFrame - fromFrame) / sampleRate * seedHz * 0.96);
        const int lagPeriods = juce::jlimit(1, longestLag, periodsAll / 5);
        int periods = periodsAll - lagPeriods;
        if (periods < 12) return result;
        const int perPeriod = juce::jlimit(8, 32, most / periods);
        if (periods * perPeriod > most) periods = most / perPeriod;
        std::vector<double> window((size_t)(periods * perPeriod)), scratch;
        for (size_t i = 0; i < window.size(); ++i) window[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * ((double)i + 0.5) / (double)window.size());
        const double centre = 0.5 * (fromFrame + toFrame);
        auto likenessAt = [&](double cents, int lag)
        { return periodLikeness(x, frames, sampleRate, centre, seedHz * std::pow(2.0, cents / 1200.0), perPeriod, lag, window, scratch); };

        // one period later: by whole cents, twelve either way; at the edge once more, sixty either way
        double best = 0.0, bestValue = -2.0;
        bool edge = !seedIsNear;
        for (const int reach : { 12, 60 })
        {
            if (seedIsNear) break;
            bestValue = -2.0;
            for (int cents = -reach; cents <= reach; ++cents)
            {
                const double value = likenessAt((double)cents, 1);
                if (value > bestValue) { bestValue = value; best = (double)cents; }
            }
            edge = std::abs(best) >= (double)reach - 0.5;
            if (!edge) break;
        }
        if (edge) return result;
        if (seedIsNear)
        {
            const int lag = juce::jlimit(1, lagPeriods, (int)(600.0 / seedWithin));
            const double reach = std::min(std::max(1.5 * seedWithin, 1.0), 800.0 / (double)lag), step = reach / 12.0;
            double fine = 0.0, fineValue = -2.0;
            int at = 0;
            for (int i = -12; i <= 12; ++i)
            {
                const double value = likenessAt(step * (double)i, lag);
                if (value > fineValue) { fineValue = value; fine = step * (double)i; at = i; }
            }
            if (std::abs(at) == 12) return result;      // the top lies outside: the seed was not that near
            const double cents = goldenMaximum([&](double c) { return likenessAt(c, lag); }, fine - step, fine + step, 0.001);
            result.likeness = likenessAt(cents, lag);
            result.lagPeriods = lag;
            result.hz = seedHz * std::pow(2.0, cents / 1200.0);
            result.periods = periods;
            result.found = true;
            return result;
        }
        // Then 4, 16, 64 ... periods later, each time four times as sharp: around the place found so far, a third
        // of a step of the stage before either way (one period later a flute's top is flat - measured on Leens'
        // Burdon 16: that first place lies up to 4 cents off; so the first of these stages looks 4 cents each way).
        double cents = best, reach = 4.0;
        std::vector<int> lags;
        for (int lag = 4; lag < lagPeriods; lag *= 4) lags.push_back(lag);
        lags.push_back(lagPeriods);
        double step = 1.0;
        for (const int lag : lags)
        {
            step = reach / 12.0;
            double fine = cents, fineValue = -2.0;
            int at = 0;
            for (int i = -12; i <= 12; ++i)
            {
                const double c = cents + step * (double)i;
                const double value = likenessAt(c, lag);
                if (value > fineValue) { fineValue = value; fine = c; at = i; }
            }
            if (std::abs(at) == 12) return result;      // no top inside: no steady period
            cents = fine;
            reach *= 0.375;
        }
        cents = goldenMaximum([&](double c) { return likenessAt(c, lagPeriods); }, cents - step, cents + step, 0.001);
        result.likeness = likenessAt(cents, lagPeriods);
        result.lagPeriods = lagPeriods;
        result.hz = seedHz * std::pow(2.0, cents / 1200.0);
        result.periods = periods;
        result.found = true;
        return result;
    }

    //==========================================================================
    // 0.9.197 The partials of a held tone (the tops of its spectrum, each to a hundredth of a bin), and how far the
    // partials of one file stand from the same partials of another. Two perspectives of one pipe hold THE SAME
    // partials - whatever the stop is: a mixture or a cornet, whose ranks do not stand exactly in tune with each
    // other, has no single period (measured on Leens' pedal Mixtur: the period measure finds nothing, likeness
    // 0.2-0.8), and each microphone hears its ranks at other strengths.
    struct Partial { double hz = 0.0, db = 0.0; int number = 0; };   // number (0.9.198): which harmonic of the pipe's pitch; 0 = a top of the spectrum
    std::vector<Partial> partialsOf(const double* x, int64_t frames, double sampleRate, double fromFrame, double toFrame)
    {
        std::vector<Partial> found;
        const int64_t span = (int64_t)(toFrame - fromFrame);
        int order = 12;
        while (order < 18 && ((int64_t)1 << (order + 1)) <= span) ++order;
        const int size = 1 << order;
        if (span < size || frames < size) return found;
        const int64_t start = juce::jlimit<int64_t>(0, frames - size, (int64_t)(0.5 * (fromFrame + toFrame)) - size / 2);
        // the transform twice as long as the sound under the window (the rest zeros): the top of a partial is read
        // between points half as far apart
        const int padded = size * 2;
        std::vector<float> buffer((size_t)padded * 2, 0.0f);
        for (int i = 0; i < size; ++i)
        {
            const double p = 2.0 * kPi * (double)i / (double)size;
            const double w = 0.35875 - 0.48829 * std::cos(p) + 0.14128 * std::cos(2.0 * p) - 0.01168 * std::cos(3.0 * p);
            buffer[(size_t)i] = (float)(x[start + i] * w);
        }
        juce::dsp::FFT fft(order + 1);
        fft.performFrequencyOnlyForwardTransform(buffer.data());
        const int top = padded / 2 - 5;
        const int low = juce::jmax(6, (int)std::ceil(18.0 * (double)padded / sampleRate));
        float peak = 0.0f;
        for (int k = low; k < top; ++k) peak = std::max(peak, buffer[(size_t)k]);
        if (peak <= 0.0f) return found;
        const float floorLevel = peak * 0.0158f;   // 36 dB under the strongest: a weaker partial stands too near the noise to be read to a hundredth
        for (int k = low; k < top; ++k)
        {
            const float m = buffer[(size_t)k];
            if (m < floorLevel || m < buffer[(size_t)k - 1] || m <= buffer[(size_t)k + 1]) continue;
            bool highest = true;
            for (int j = 2; j <= 4 && highest; ++j) highest = m > buffer[(size_t)(k - j)] && m > buffer[(size_t)(k + j)];
            if (!highest) continue;
            const double a = std::log((double)std::max(buffer[(size_t)k - 1], 1.0e-30f)), b = std::log((double)m), c = std::log((double)std::max(buffer[(size_t)k + 1], 1.0e-30f));
            const double curve = a - 2.0 * b + c;
            const double offset = curve < -1.0e-12 ? juce::jlimit(-0.5, 0.5, 0.5 * (a - c) / curve) : 0.0;
            found.push_back({ ((double)k + offset) * sampleRate / (double)padded, 20.0 * std::log10((double)m / (double)peak) });
        }
        std::sort(found.begin(), found.end(), [](const Partial& p, const Partial& q) { return p.db > q.db; });
        if (found.size() > 32) found.resize(32);
        return found;
    }

    // The cents the partials of 'other' stand above the same partials of 'reference' (the weighted middle value:
    // a partial counts by its frequency - a bin is fewer cents up there - and by the weaker of its two levels).
    // 'about' = where the shift is expected (from the period measure, else from what the program takes the two
    // files for): a partial of the other file is the same partial only within 8 cents of that.
    bool partialShift(const std::vector<Partial>& reference, const std::vector<Partial>& other, double about, double& cents, int& matched, double& spread, double within = 8.0)
    {
        std::vector<std::pair<double, double>> values;   // cents, weight
        for (size_t i = 0; i < reference.size() && i < 20; ++i)
        {
            const auto& r = reference[i];
            const Partial* nearest = nullptr;
            for (const auto& o : other)
                if (std::abs(1200.0 * std::log2(o.hz / r.hz) - about) <= within && (nearest == nullptr || o.db > nearest->db)) nearest = &o;
            if (nearest == nullptr || std::abs(nearest->db - r.db) > 30.0) continue;
            values.push_back({ 1200.0 * std::log2(nearest->hz / r.hz), r.hz * std::pow(10.0, std::min(r.db, nearest->db) / 20.0) });
        }
        matched = (int)values.size();
        if (values.empty()) return false;
        auto middle = [](std::vector<std::pair<double, double>> v)
        {
            std::sort(v.begin(), v.end());
            double total = 0.0, run = 0.0;
            for (const auto& p : v) total += p.second;
            for (const auto& p : v) { run += p.second; if (run >= 0.5 * total) return p.first; }
            return v.back().first;
        };
        cents = middle(values);
        for (auto& p : values) p.first = std::abs(p.first - cents);
        spread = middle(values);
        return true;
    }

    //==========================================================================
    // 0.9.198 SINGLE HARMONICS CUT OUT OF THE SOUND: a steep band-pass 1.2 semitones wide that shifts no phase, and
    // each band measured with the period measure above. A harmonic is one sine of ONE pipe - in a mixture or a
    // cornet too, whose ranks have no period in common - and in every perspective of one take it stands at the same
    // place, however loud each microphone hears it. 0.9.197 had the period measure of the whole sound alone and a
    // comparison of spectrum tops beside it.
    struct Spectrum
    {
        std::vector<float> bins;          // interleaved, bins 0 .. size / 2
        int order = 0;
        int64_t start = 0, length = 0;    // the part of the file that was transformed
        double sampleRate = 0.0;
    };
    inline bool spectrumOf(const double* x, int64_t frames, double sampleRate, double fromFrame, double toFrame, Spectrum& s)
    {
        // a second and a half more at either end where the file has it: a narrow band rings that long (16' C: a second)
        const int64_t margin = (int64_t)(1.5 * sampleRate);
        s.start = std::max<int64_t>(0, (int64_t)fromFrame - margin);
        const int64_t end = std::min<int64_t>(frames, (int64_t)toFrame + margin);
        s.length = end - s.start;
        s.sampleRate = sampleRate;
        if (s.length < 2048) return false;
        s.order = 11;
        while (((int64_t)1 << s.order) < s.length) ++s.order;
        if (s.order > 22) return false;
        const size_t size = (size_t)1 << s.order;
        s.bins.assign(size * 2, 0.0f);
        const int64_t fade = std::max<int64_t>(8, std::min<int64_t>(s.length / 8, (int64_t)(0.05 * sampleRate)));
        for (int64_t i = 0; i < s.length; ++i)
        {
            double g = 1.0;
            if (i < fade) g = 0.5 - 0.5 * std::cos(kPi * ((double)i + 0.5) / (double)fade);
            else if (i >= s.length - fade) g = 0.5 - 0.5 * std::cos(kPi * ((double)(s.length - i) - 0.5) / (double)fade);
            s.bins[(size_t)i] = (float)(x[s.start + i] * g);
        }
        juce::dsp::FFT fft(s.order);
        fft.performRealOnlyForwardTransform(s.bins.data(), true);
        return true;
    }
    // The strongest place of the spectrum within reachCents of hz.
    inline double strongestNear(const Spectrum& s, double hz, double reachCents)
    {
        const int half = (1 << s.order) / 2;
        const double binHz = s.sampleRate / (double)(2 * half);
        const int low = std::max(2, (int)std::floor(hz * std::pow(2.0, -reachCents / 1200.0) / binHz));
        const int high = std::min(half - 3, (int)std::ceil(hz * std::pow(2.0, reachCents / 1200.0) / binHz));
        if (high < low) return nanValue();
        auto power = [&](int k) { const double re = s.bins[(size_t)k * 2], im = s.bins[(size_t)k * 2 + 1]; return re * re + im * im; };
        int best = low;
        double bestPower = -1.0;
        for (int k = low; k <= high; ++k) { const double p = power(k); if (p > bestPower) { bestPower = p; best = k; } }
        if (!(bestPower > 0.0)) return nanValue();
        const double a = std::log(std::max(power(best - 1), 1.0e-300)), b = std::log(bestPower), c = std::log(std::max(power(best + 1), 1.0e-300));
        const double curve = a - 2.0 * b + c;
        const double offset = curve < -1.0e-12 ? juce::jlimit(-0.5, 0.5, 0.5 * (a - c) / curve) : 0.0;
        return ((double)best + offset) * binHz;
    }
    struct BandTone
    {
        std::vector<double> y;            // the band as sound, frame 0 = Spectrum::start
        double from = 0.0, to = 0.0;      // the part of it to be measured
        double level = 0.0, unrest = 1.0e9;
        bool ok = false;
    };
    // The band around hz cut out of the spectrum and brought back as sound: untouched 0.4 semitone either side,
    // down to nothing at 0.6. 'unrest' = (loudest - softest) / mean of the level taken over windowSeconds - two
    // pipes beating inside the band show there.
    inline void cutBand(const Spectrum& s, juce::dsp::FFT& fft, double hz, std::vector<float>& work, double fromFrame, double toFrame, double windowSeconds, BandTone& tone)
    {
        const size_t size = (size_t)1 << s.order;
        const double binHz = s.sampleRate / (double)size;
        double lowFlat = hz * std::pow(2.0, -0.4 / 12.0), lowEdge = hz * std::pow(2.0, -0.6 / 12.0);
        double highFlat = hz * std::pow(2.0, 0.4 / 12.0), highEdge = hz * std::pow(2.0, 0.6 / 12.0);
        lowFlat = std::min(lowFlat, hz - 3.0 * binHz);   lowEdge = std::min(lowEdge, lowFlat - 3.0 * binHz);
        highFlat = std::max(highFlat, hz + 3.0 * binHz); highEdge = std::max(highEdge, highFlat + 3.0 * binHz);
        work.assign(size * 2, 0.0f);
        const int first = std::max(1, (int)std::ceil(lowEdge / binHz)), last = std::min((int)(size / 2) - 1, (int)std::floor(highEdge / binHz));
        for (int k = first; k <= last; ++k)
        {
            const double f = (double)k * binHz;
            double g = 1.0;
            if (f < lowFlat) g = 0.5 - 0.5 * std::cos(kPi * (f - lowEdge) / (lowFlat - lowEdge));
            else if (f > highFlat) g = 0.5 - 0.5 * std::cos(kPi * (highEdge - f) / (highEdge - highFlat));
            work[(size_t)k * 2] = (float)(s.bins[(size_t)k * 2] * g);
            work[(size_t)k * 2 + 1] = (float)(s.bins[(size_t)k * 2 + 1] * g);
        }
        fft.performRealOnlyInverseTransform(work.data());
        tone.y.resize((size_t)s.length);
        for (int64_t i = 0; i < s.length; ++i) tone.y[(size_t)i] = (double)work[(size_t)i];
        // measured: the held part, kept clear of the transformed part's ends by what the band rings
        const double ring = 2.5 / (highEdge - lowEdge) * s.sampleRate;
        tone.from = std::max(fromFrame - (double)s.start, ring);
        tone.to = std::min(toFrame - (double)s.start, (double)s.length - 1.0 - ring);
        if (tone.to - tone.from < 0.3 * (toFrame - fromFrame)) return;
        const int64_t window = std::max<int64_t>(64, (int64_t)(windowSeconds * s.sampleRate)), hop = std::max<int64_t>(1, window / 2);
        double sum = 0.0, lowest = 1.0e300, highest = 0.0;
        int n = 0;
        for (int64_t p = (int64_t)tone.from; p + window <= (int64_t)tone.to; p += hop)
        {
            double e = 0.0;
            for (int64_t i = 0; i < window; ++i) e += tone.y[(size_t)(p + i)] * tone.y[(size_t)(p + i)];
            const double r = std::sqrt(e / (double)window);
            sum += r; lowest = std::min(lowest, r); highest = std::max(highest, r); ++n;
        }
        if (n < 4 || !(sum > 0.0)) return;
        tone.level = sum / (double)n;
        tone.unrest = (highest - lowest) / tone.level;
        tone.ok = true;
    }
    inline double weightedMiddle(std::vector<std::pair<double, double>> v)     // value, weight
    {
        if (v.empty()) return nanValue();
        std::sort(v.begin(), v.end());
        double total = 0.0, run = 0.0;
        for (const auto& p : v) total += p.second;
        for (const auto& p : v) { run += p.second; if (run >= 0.5 * total) return p.first; }
        return v.back().first;
    }
    struct HarmonicInput { const double* x = nullptr; int64_t frames = 0; double sampleRate = 0.0, from = 0.0, to = 0.0, about = 0.0; };
    struct HarmonicResult
    {
        std::vector<double> cents, spread;   // each file against the first
        int used = 0, examined = 0;
        int steadiness = 2;                  // 0 steady harmonics, 1 fairly steady, 2 unsteady ones alone
        double fundamentalHz = nanValue();   // of the first file: its loudest numbered harmonic taken, divided by its number
        int fundamentalBy = 0;
        double middleHz = 0.0;               // where the harmonics taken lie (the middle one by frequency)
        juce::String told;
        juce::StringArray trace;             // why a harmonic was not taken
        // 0.9.199: every harmonic measured in every file (all kinds), for the pitch of the pipe itself; and how far
        // the mean of the harmonics taken is known (their scatter over the root of their number)
        struct Row { int number = 0, kind = 2; double firstHz = 0.0; std::vector<double> cents; };
        std::vector<Row> rows;
        std::vector<double> error;
    };
    // The files of one pipe (its perspectives) against the first, by harmonics cut out of each. 'candidates' = the
    // harmonics of the first file in the order they are tried (the caller: the harmonics of the pipe's pitch the
    // program finds sounding, loudest first, then other tops of the spectrum); those within 30 dB of the loudest,
    // ten looked at at the most. Each is cut out of EVERY file - its band laid where that file has it ('about' =
    // where the file is expected against the first, then the strongest place within 60 cents of that) - and
    // measured by the period measure. The steadiest kind found decides; of several their mean (see below).
    inline bool harmonicShifts(const std::vector<HarmonicInput>& in, const std::vector<Partial>& candidates, double pipeHz, HarmonicResult& out)
    {
        const size_t count = in.size();
        if (count < 2 || candidates.empty()) return false;
        std::vector<Spectrum> spectra(count);
        std::map<int, std::unique_ptr<juce::dsp::FFT>> transforms;
        for (size_t i = 0; i < count; ++i)
        {
            if (!spectrumOf(in[i].x, in[i].frames, in[i].sampleRate, in[i].from, in[i].to, spectra[i])) return false;
            if (transforms.find(spectra[i].order) == transforms.end()) transforms[spectra[i].order] = std::make_unique<juce::dsp::FFT>(spectra[i].order);
        }
        struct Candidate { double hz = 0.0, weight = 0.0, unrest = 0.0, firstHz = 0.0; int number = 0; std::vector<double> cents; };
        std::vector<Candidate> taken;
        std::vector<float> work;
        const double windowSeconds = std::max(0.03, 8.0 / std::max(8.0, pipeHz));
        auto kindOf = [](double unrest) { return unrest <= 0.35 ? 0 : (unrest <= 0.75 ? 1 : 2); };
        auto what = [](const Partial& p) { return (p.number > 0 ? "harmonic " + juce::String(p.number) : juce::String("the top")) + " at " + juce::String(p.hz, 1) + " Hz"; };
        int steady = 0;
        for (const auto& p : candidates)
        {
            if (out.examined >= 12 || steady >= 8) break;      // 0.9.199: eight steady ones (0.9.198: three, the middle one taken)
            if (p.db < -50.0) continue;
            bool shares = false;      // nearer than a semitone and a half to one taken: it lies in that one's band
            for (const auto& t : taken) shares = shares || std::abs(1200.0 * std::log2(p.hz / t.hz)) < 150.0;
            if (shares) continue;
            ++out.examined;
            Candidate c;
            c.hz = p.hz; c.weight = std::pow(10.0, p.db / 20.0); c.number = p.number;
            c.cents.assign(count, nanValue());
            double firstHz = 0.0;
            bool all = true;
            for (size_t i = 0; i < count && all; ++i)
            {
                const double centre = p.hz * std::pow(2.0, in[i].about / 1200.0);
                if (centre < 12.0 || centre > 0.42 * in[i].sampleRate) { all = false; break; }
                const double top = strongestNear(spectra[i], centre, 60.0);
                if (!std::isfinite(top)) { all = false; break; }
                BandTone tone;
                cutBand(spectra[i], *transforms[spectra[i].order], top, work, in[i].from, in[i].to, windowSeconds, tone);
                if (!tone.ok) { out.trace.add(what(p) + ": file " + juce::String((int)i + 1) + " - the held part is too short for so narrow a band"); all = false; break; }
                // the top of the band is known to about half of what the transformed length tells apart
                const double within = std::max(1.0, 0.5 * 1200.0 * std::log2(1.0 + in[i].sampleRate / (double)spectra[i].length / top));
                const auto fine = finePitch(tone.y.data(), (int64_t)tone.y.size(), in[i].sampleRate, top, tone.from, tone.to, 32768, 256, within);
                if (!fine.found || fine.likeness < 0.8)
                {
                    out.trace.add(what(p) + ": file " + juce::String((int)i + 1) + (fine.found ? " is like itself only " + juce::String(fine.likeness, 2) + " there" : juce::String(" has no one pitch there")));
                    all = false; break;
                }
                if (i == 0) firstHz = fine.hz;
                c.cents[i] = 1200.0 * std::log2(fine.hz / firstHz);
                // a band that is not like itself a while later (two pipes beating, noise) counts as its unrest too
                c.unrest = std::max(c.unrest, std::max(tone.unrest, fine.likeness >= 0.98 ? 0.0 : (fine.likeness >= 0.9 ? 0.5 : 1.0)));
            }
            if (!all) continue;
            c.firstHz = firstHz;
            if (kindOf(c.unrest) == 0) ++steady;
            taken.push_back(std::move(c));
        }
        if (taken.empty()) return false;
        int kind = 2;
        for (const auto& t : taken) kind = std::min(kind, kindOf(t.unrest));
        out.steadiness = kind;
        out.cents.assign(count, 0.0); out.spread.assign(count, 0.0);
        juce::StringArray named;
        double loudest = -1.0;
        for (const auto& t : taken)
            if (kindOf(t.unrest) == kind)
            {
                ++out.used;
                named.add((t.number > 0 ? "harmonic " + juce::String(t.number) + " (" : juce::String("a top of the spectrum (")) + juce::String(t.firstHz, 3) + " Hz)");
                if (t.number > 0 && t.weight > loudest) { loudest = t.weight; out.fundamentalHz = t.firstHz / (double)t.number; out.fundamentalBy = t.number; }
            }
        // Of several harmonics the middle one, each counted by its FREQUENCY: a band is measured to so many
        // thousandths of a Hz whatever its place, which is fewer cents the higher it lies (measured on Leens' Burdon
        // 16: its fundamental at 38 Hz alone put a far perspective 0.9 cent off, which no other measure confirmed).
        // 0.9.199 THE MEAN OF ALL OF THEM (the user: "several of the loudest - only that gives a mean"): around the
        // middle one those that stand with it (within three times their middle distance from it, 0.15 cent at the
        // least - a harmonic beside which another pipe or a hum line stands falls out), each by the SQUARE of its
        // frequency (its error in cents falls with its frequency).
        out.error.assign(count, 0.0);
        for (size_t i = 0; i < count; ++i)
        {
            std::vector<std::pair<double, double>> values;
            for (const auto& t : taken) if (kindOf(t.unrest) == kind) values.push_back({ t.cents[i], t.hz });
            const double middle = weightedMiddle(values);
            auto away = values;
            for (auto& v : away) v.first = std::abs(v.first - middle);
            const double reach = std::max(0.15, 3.0 * weightedMiddle(away));
            double sum = 0.0, weights = 0.0;
            int kept = 0;
            for (const auto& v : values)
                if (std::abs(v.first - middle) <= reach) { sum += v.first * v.second * v.second; weights += v.second * v.second; ++kept; }
            out.cents[i] = weights > 0.0 ? sum / weights : middle;
            double squares = 0.0;
            for (const auto& v : values)
                if (std::abs(v.first - middle) <= reach)
                {
                    out.spread[i] = std::max(out.spread[i], std::abs(v.first - out.cents[i]));
                    squares += (v.first - out.cents[i]) * (v.first - out.cents[i]) * v.second * v.second;
                }
            out.error[i] = kept >= 2 && weights > 0.0 ? std::sqrt(squares / weights / (double)(kept - 1)) : 0.0;
        }
        for (const auto& t : taken) out.rows.push_back({ t.number, kindOf(t.unrest), t.firstHz, t.cents });
        {
            std::vector<std::pair<double, double>> places;
            for (const auto& t : taken) if (kindOf(t.unrest) == kind) places.push_back({ t.hz, t.hz });
            out.middleHz = weightedMiddle(places);
        }
        out.told = named.joinIntoString(", ");
        return true;
    }

    //==========================================================================
    // 0.9.198 THE LINES OF THE SPECTRUM, for a pipe no steady harmonic can be cut out of. Measured on Leens' pedal
    // Mixtur (059-B, the recorded layer): around its harmonic at 3068 Hz stand ten lines within 6 cents (its ranks,
    // doubled, and the wind's own slow sway beside each), every microphone hears another of them as the strongest -
    // the band as a whole told up to 1.1 c between perspectives whose single lines agree to 0.01 c. So: the lines
    // themselves (the held part under a Blackman window, the transform four times as long: lines half a Hz apart
    // stand apart), and the ONE shift that lays most lines of one file on lines of the other.
    inline std::vector<Partial> spectrumLines(const double* x, int64_t frames, double sampleRate, double fromFrame, double toFrame)
    {
        std::vector<Partial> found;
        const int64_t span = (int64_t)(toFrame - fromFrame);
        int order = 12;
        while (order < 18 && ((int64_t)1 << (order + 1)) <= span) ++order;
        const int size = 1 << order;
        if (span < size || frames < size) return found;
        const int64_t start = juce::jlimit<int64_t>(0, frames - size, (int64_t)(0.5 * (fromFrame + toFrame)) - size / 2);
        const int padded = size * 4;
        std::vector<float> buffer((size_t)padded * 2, 0.0f);
        for (int i = 0; i < size; ++i)
        {
            const double p = 2.0 * kPi * (double)i / (double)size;
            buffer[(size_t)i] = (float)(x[start + i] * (0.42 - 0.5 * std::cos(p) + 0.08 * std::cos(2.0 * p)));
        }
        juce::dsp::FFT fft(order + 2);
        fft.performFrequencyOnlyForwardTransform(buffer.data());
        const int top = padded / 2 - 4;
        const int low = juce::jmax(6, (int)std::ceil(20.0 * (double)padded / sampleRate));
        float peak = 0.0f;
        for (int k = low; k < top; ++k) peak = std::max(peak, buffer[(size_t)k]);
        if (peak <= 0.0f) return found;
        const float floorLevel = peak * 0.01f;      // 40 dB under the strongest line
        for (int k = low; k < top; ++k)
        {
            const float m = buffer[(size_t)k];
            if (m < floorLevel || m <= buffer[(size_t)k - 1] || m < buffer[(size_t)k + 1] || m <= buffer[(size_t)k - 2] || m <= buffer[(size_t)k + 2]) continue;
            const double a = std::log((double)std::max(buffer[(size_t)k - 1], 1.0e-30f)), b = std::log((double)m), c = std::log((double)std::max(buffer[(size_t)k + 1], 1.0e-30f));
            const double curve = a - 2.0 * b + c;
            const double offset = curve < -1.0e-12 ? juce::jlimit(-0.5, 0.5, 0.5 * (a - c) / curve) : 0.0;
            found.push_back({ ((double)k + offset) * sampleRate / (double)padded, 20.0 * std::log10((double)m / (double)peak) });
        }
        std::sort(found.begin(), found.end(), [](const Partial& p, const Partial& q) { return p.db > q.db; });
        if (found.size() > 240) found.resize(240);
        std::sort(found.begin(), found.end(), [](const Partial& p, const Partial& q) { return p.hz < q.hz; });
        return found;
    }
    // The cents the lines of 'other' stand above the same lines of 'reference': every shift within 'reach' of
    // 'about' is tried in steps of a fiftieth of a cent and the one that lays the most lines on lines taken (a line
    // counts by the weaker of its two levels, never by which is the stronger: that differs from microphone to
    // microphone; two lines are the same within 0.03 Hz, a tenth of a cent at the least); then the middle one of
    // what the lines laid on each other say. 'margin' = how much more that shift lays on each other than the best
    // shift at least 0.3 cent away (a comb of lines evenly spaced fits itself one tooth further too).
    inline bool lineShift(const std::vector<Partial>& reference, const std::vector<Partial>& other, double about, double reach,
                          double& cents, int& matched, double& spread, double& margin)
    {
        matched = 0; spread = 0.0; margin = 0.0; cents = about;
        if (reference.size() < 5 || other.size() < 5) return false;
        struct Line { double place, weight, tolerance, hz; };
        auto prepared = [](const std::vector<Partial>& lines)
        {
            std::vector<Line> out;
            for (const auto& l : lines)
                out.push_back({ 1200.0 * std::log2(l.hz), juce::jlimit(0.05, 1.0, (40.0 + l.db) / 40.0), std::max(0.1, 1731.0 * 0.03 / l.hz), l.hz });
            return out;       // by place already: the lines come sorted by frequency
        };
        const auto a = prepared(reference), b = prepared(other);
        // the line of b nearest to a place
        auto nearest = [&](double place) -> const Line*
        {
            auto it = std::lower_bound(b.begin(), b.end(), place, [](const Line& l, double p) { return l.place < p; });
            const Line* best = nullptr;
            if (it != b.end()) best = &*it;
            if (it != b.begin() && (best == nullptr || std::abs((it - 1)->place - place) < std::abs(best->place - place))) best = &*(it - 1);
            return best;
        };
        auto scoreAt = [&](double shift)
        {
            double score = 0.0;
            for (const auto& l : a)
            {
                const Line* n = nearest(l.place + shift);
                if (n == nullptr) continue;
                const double off = std::abs(n->place - l.place - shift);
                if (off < l.tolerance) score += std::min(l.weight, n->weight) * (1.0 - off / l.tolerance);
            }
            return score;
        };
        const double step = 0.02;
        const int steps = (int)std::ceil(reach / step);
        std::vector<double> scores((size_t)(2 * steps + 1));
        int bestAt = 0;
        for (int i = -steps; i <= steps; ++i)
        {
            scores[(size_t)(i + steps)] = scoreAt(about + step * (double)i);
            if (scores[(size_t)(i + steps)] > scores[(size_t)(bestAt + steps)]) bestAt = i;
        }
        const double best = scores[(size_t)(bestAt + steps)];
        if (!(best > 0.0)) return false;
        double second = 0.0;
        for (int i = -steps; i <= steps; ++i)
            if (std::abs(i - bestAt) * step >= 0.3) second = std::max(second, scores[(size_t)(i + steps)]);
        margin = second > 0.0 ? best / second : 100.0;
        const double shift = about + step * (double)bestAt;
        std::vector<std::pair<double, double>> values;
        for (const auto& l : a)
        {
            const Line* n = nearest(l.place + shift);
            if (n != nullptr && std::abs(n->place - l.place - shift) < l.tolerance)
                values.push_back({ n->place - l.place, std::min(l.weight, n->weight) * l.hz });
        }
        matched = (int)values.size();
        if (matched < 5) return false;
        cents = weightedMiddle(values);
        for (auto& v : values) v.first = std::abs(v.first - cents);
        spread = weightedMiddle(values);
        return true;
    }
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
            r.attackChiffOff = stop->attackChiffOff;   // 0.9.214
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
                    // 0.9.214: from the organ's pitch; 0.9.216: a key that plays the pipe of the key below is judged by that pipe
                    const int judged = rank->repeatsKey[(size_t)note] >= 0 ? (int)rank->repeatsKey[(size_t)note] : note;
                    if (std::abs((double)rank->rawTuningCents[(size_t)judged] - (double)rank->diapasonBaseCents) > limit) r.faulty.set((size_t)note);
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
    if (options.perspectives) return runPerspectiveRetune(planGiven, options, progress);   // 0.9.197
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

//==============================================================================
// 0.9.197 THE PERSPECTIVES OF ONE PIPE BROUGHT TOGETHER ("--retune-perspectives"; the user, 22 Dec 2026, after
// Leens: the files of the perspective "Organist" sound up to 13 cents from the other four on the same pipe, and
// "pro tuto verzi retune-write chceme vzdy preulozit pouze ty soubory, kterym se zmeni ladeni, aby perspektivy byly
// perfektne ladenim pri sobe. Ostatni soubory musi zustat beze zmeny").
//   * One pipe = the files of one name in the folders of a stop's perspectives. Each is measured over the same held
//     part (seconds from the file's start): its pitch by the period (finePitch) and its partials against the first
//     perspective's (partialShift). The period measure is taken when it holds in every perspective (likeness 0.98);
//     else the partials (mixtures, noisy takes). The two must not contradict each other by more than a cent.
//   * The reference is where most of the perspectives stand (within perspectiveCents of each other). A file that
//     stands off it is resampled to it - loops carried along as the 440 Hz retune does, its releases by the same
//     ratio - and takes the smpl chunk of the files it now agrees with. A file that agrees in its sound but carries
//     another chunk gets the chunk alone.
//   * Nothing else is read for writing, nothing else is written: no file at its place is touched, nothing is filled,
//     nothing is brought to 440 Hz, no configuration is written.
SamplerEngine::RetuneResult SamplerEngine::runPerspectiveRetune(const RetunePlan& plan, const RetuneOptions& options,
    const std::function<bool(double, const juce::String&)>& progress)
{
    using namespace retune;
    RetuneResult result;
    juce::StringArray notes;
    const double limit = juce::jlimit(0.02, 50.0, options.perspectiveCents);
    const double chunkLimit = juce::jlimit(0.01, 50.0, options.chunkCents);     // 0.9.201
    const double layerLimit = juce::jlimit(0.02, 50.0, options.layerCents);

    // The stops, each with the ranks (perspectives) that take part.
    struct StopGroup { juce::String name; int manual = 0; std::vector<int> ranks; };
    std::vector<StopGroup> stops;
    {
        std::map<juce::String, int> index;
        std::set<juce::String> seenFolders;
        for (int i = 0; i < (int)plan.ranks.size(); ++i)
        {
            const auto& r = plan.ranks[(size_t)i];
            if (r.skip) { notes.add("Left as it is: " + r.stop + " (" + r.folder.getFullPathName() + ") - " + r.skipWhy); ++result.skipped; continue; }
            if (options.onlyUnder != juce::File() && !r.folder.isAChildOf(options.onlyUnder))
            { notes.add("Refused: " + r.folder.getFullPathName() + " lies outside " + options.onlyUnder.getFullPathName()); ++result.skipped; continue; }
            bool leave = false;
            for (const auto& part : options.leaveStops)
                if (part.trim().isNotEmpty() && (r.stop.containsIgnoreCase(part.trim()) || r.folder.getFileName().containsIgnoreCase(part.trim()))) leave = true;
            if (leave) { notes.add("Left as it is BY ORDER: " + r.stop + " (" + r.folder.getFullPathName() + ")"); ++result.skipped; continue; }
            if (!seenFolders.insert(r.folder.getFullPathName().toLowerCase()).second) continue;   // a folder two rows play: once
            const auto key = juce::String(r.manual) + "|" + r.ownerStop.toLowerCase();
            auto found = index.find(key);
            if (found == index.end())
            {
                index[key] = (int)stops.size();
                stops.push_back({ r.ownerStop, r.manual, {} });
                found = index.find(key);
            }
            stops[(size_t)found->second].ranks.push_back(i);
            ++result.folders;
        }
    }

    // The pipes: a file name in the perspectives of one stop.
    struct Member
    {
        int rank = -1;
        juce::File file;
        std::vector<juce::File> releases;
        int note = -1, layer = 0, source = 0;
        double pitch = retune::nanValue();
    };
    struct Unit { int stop = 0; juce::String name; std::vector<Member> members; };
    std::vector<Unit> units;
    for (int si = 0; si < (int)stops.size(); ++si)
    {
        const auto& group = stops[(size_t)si];
        if (group.ranks.size() < 2)
        {
            const auto& r = plan.ranks[(size_t)group.ranks.front()];
            notes.add("One perspective only, nothing to compare: " + group.name + " (" + r.folder.getFullPathName() + ")");
            continue;
        }
        std::map<juce::String, int> unitOfName;
        for (const int rankIndex : group.ranks)
        {
            const auto& r = plan.ranks[(size_t)rankIndex];
            std::map<juce::String, const RetunePlan::Sound*> byName;
            for (const auto& sound : r.sounds)
                if (r.folder.getChildFile(sound.file).existsAsFile() && sound.file.endsWithIgnoreCase(".wav")) byName[sound.file.toLowerCase()] = &sound;
            // the release files: with the attack of their name, else with the first attack of their number
            std::map<juce::String, std::vector<juce::File>> releasesOf;
            for (const auto& child : r.folder.findChildFiles(juce::File::findDirectories, false))
            {
                if (!child.getFileName().startsWithIgnoreCase("rel") || !folderHasNumberedWavFiles(child)) continue;
                for (const auto& file : child.findChildFiles(juce::File::findFiles, false, "*.wav"))
                {
                    const auto lower = file.getFileName().toLowerCase();
                    if (byName.count(lower) > 0) { releasesOf[lower].push_back(file); continue; }
                    const int number = extractMidiFromFilename(file.getFileName());
                    juce::String attack;
                    if (number >= 0)
                        for (const auto& [name, sound] : byName)
                            if (sound->layer == 0 && extractMidiFromFilename(sound->file) == number) { attack = name; break; }
                    if (attack.isNotEmpty()) releasesOf[attack].push_back(file);
                    else notes.add("Left as it is: " + file.getFullPathName() + " - a release without an attack file of its number");
                }
            }
            for (const auto& [lower, sound] : byName)
            {
                Member m;
                m.rank = rankIndex; m.file = r.folder.getChildFile(sound->file);
                m.note = sound->note; m.layer = sound->layer; m.source = sound->pitchSource; m.pitch = sound->pitch;
                if (const auto found = releasesOf.find(lower); found != releasesOf.end()) m.releases = found->second;
                auto unit = unitOfName.find(lower);
                if (unit == unitOfName.end())
                {
                    unitOfName[lower] = (int)units.size();
                    units.push_back({ si, sound->file, {} });
                    unit = unitOfName.find(lower);
                }
                units[(size_t)unit->second].members.push_back(std::move(m));
            }
        }
    }
    std::vector<int> work;
    int alone = 0;
    for (int i = 0; i < (int)units.size(); ++i) { if (units[(size_t)i].members.size() >= 2) work.push_back(i); else ++alone; }
    if (alone > 0) notes.add(juce::String(alone) + " file(s) stand in one perspective of their stop alone (no file of that name in another): nothing to compare, left as they are");

    struct ReleaseOut
    {
        juce::File file;
        double chunkBefore = retune::nanValue(), chunkAfter = retune::nanValue(), shift = 0.0;
        int64_t framesIn = 0, framesOut = 0;
        juce::String how;                 // 0.9.199 (alignLayers): which recording the release was found to belong to
    };
    struct MemberOut
    {
        // 0.9.199: the measuring pass decides (move), the writing pass acts; between them the layers are aligned
        bool move = false;
        double soundHz = 0.0, error = 0.0, lineCents = retune::nanValue(), lineSpread = retune::nanValue();
        int lines = 0;
        std::vector<double> releaseShift;   // alignLayers: per release file the cents it is moved by (NaN: as the attack of its name)
        juce::StringArray releaseHow;
        double chunk = retune::nanValue(), periodCents = retune::nanValue(), likeness = 0.0, partialCents = retune::nanValue(), partialSpread = retune::nanValue();
        double value = retune::nanValue(), fromReference = retune::nanValue(), shift = retune::nanValue(), newChunk = retune::nanValue(), repairedDb = 0.0;
        int lagPeriods = 0, partials = 0, action = 0;   // action: 0 stays as it is, 1 resampled, 2 the smpl chunk alone
        int64_t framesIn = 0, framesOut = 0;
        int loopsIn = 0, loopsOut = 0;
        bool agrees = false, doubtful = false;
        std::vector<Fit> fits;
        std::vector<ReleaseOut> releases;
        juce::String note;
    };
    struct UnitOut
    {
        bool done = false, uncertain = false, noMajority = false;
        juce::String error, method, why, measuredBy;
        double disagreement = retune::nanValue(), reference = retune::nanValue(), heldFrom = 0.0, heldTo = 0.0;
        int agreeing = 0;
        std::vector<MemberOut> members;
        juce::StringArray notes;
        // 0.9.199
        double anchor = retune::nanValue();        // the smpl chunk most of the agreeing files carry
        double seedSemis = retune::nanValue();     // what the program takes the first file for (MIDI semitones): the chunk's own terms
        double pitchCents = retune::nanValue();    // the pipe by its sound, at the reference, in cents from seedSemis
        double pitchError = retune::nanValue();
        int pitchBy = 0, pitchHarmonics = 0;       // the lowest harmonic (of the chunk's pitch) that sounds; how many stand with it
        double lowHz = retune::nanValue();         // that harmonic's frequency at the reference
        double newChunk = retune::nanValue();      // the chunk of every file of the pipe from now on
        bool chunkBySound = false;
        double layerShift = 0.0;                   // alignLayers: the cents that bring this layer to its key's plain file
        double layerStands = 0.0;                  // where its lowest sounding harmonic stands against the plain file's (cents)
        bool layerKnown = false;
        juce::String layerNote, layerTo;           // layerTo: the plain file it was brought to (the report)
    };
    std::vector<UnitOut> outs(work.size());
    std::atomic<int> finished{ 0 };
    std::atomic<bool> cancel{ false };
    std::mutex progressMutex;
    juce::uint32 lastProgress = 0;
    const int total = (int)work.size();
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
    const double overs = 0.99999, repairedPeak = 0.9886;
    auto hzOf = [](double semitones) { return 440.0 * std::pow(2.0, (semitones - 69.0) / 12.0); };

    parallelFor((int)work.size(), [&](int index, int)
    {
        if (cancel.load()) return;
        const auto& u = units[(size_t)work[(size_t)index]];
        auto& o = outs[(size_t)index];
        const int count = (int)u.members.size();
        o.members.resize((size_t)count);
        auto leftUncertain = [&](const juce::String& why) { o.why = why; o.uncertain = true; o.done = true; report(u.name); };
        try
        {
            std::vector<Wav> wavs((size_t)count);
            juce::String error;
            for (int i = 0; i < count; ++i)
            {
                if (!readWav(u.members[(size_t)i].file, wavs[(size_t)i], error)) { o.error = u.members[(size_t)i].file.getFullPathName() + ": " + error; report(u.name); return; }
                auto& m = o.members[(size_t)i];
                m.chunk = wavs[(size_t)i].pitch(); m.framesIn = m.framesOut = wavs[(size_t)i].frames;
                m.loopsIn = m.loopsOut = (int)wavs[(size_t)i].loops.size();
            }
            // The held part every perspective has, in seconds from the file's start: between the loops' ends, else
            // the middle of the shortest file; four seconds of it at the most.
            double from = 0.0, to = 1.0e9, shortest = 1.0e9;
            bool loopsEverywhere = true;
            for (const auto& w : wavs)
            {
                shortest = std::min(shortest, (double)w.frames / w.sampleRate);
                if (w.loops.empty()) { loopsEverywhere = false; continue; }
                int64_t first = w.loops.front().start, last = w.loops.front().end;
                for (const auto& loop : w.loops) { first = std::min(first, loop.start); last = std::max(last, loop.end); }
                from = std::max(from, (double)first / w.sampleRate);
                to = std::min(to, (double)last / w.sampleRate);
            }
            if (!loopsEverywhere || to - from < 0.25) { from = 0.3 * shortest; to = 0.8 * shortest; }
            if (to - from > 6.0) { const double middle = 0.5 * (from + to); from = middle - 3.0; to = middle + 3.0; }
            o.heldFrom = from; o.heldTo = to;
            if (to - from < 0.08) { leftUncertain("too short to be measured"); return; }

            // What the program takes each file for: where the search begins.
            std::vector<double> seedHz((size_t)count, nanValue());
            double common = nanValue();
            for (int i = 0; i < count; ++i)
            {
                double pitch = u.members[(size_t)i].pitch;
                if (!std::isfinite(pitch)) pitch = wavs[(size_t)i].pitch();
                if (!std::isfinite(pitch)) continue;
                seedHz[(size_t)i] = hzOf(pitch);
                if (std::isnan(common)) common = seedHz[(size_t)i];
            }
            if (std::isnan(common)) { leftUncertain("no pitch known for any of its files"); return; }
            for (auto& seed : seedHz) if (std::isnan(seed)) seed = common;

            std::vector<std::vector<Partial>> tops((size_t)count);
            std::vector<HarmonicInput> sounds((size_t)count);
            std::vector<char> periodGood((size_t)count, 0);
            for (int i = 0; i < count; ++i)
            {
                const auto& w = wavs[(size_t)i];
                auto& m = o.members[(size_t)i];
                const double first = from * w.sampleRate, last = std::min(to * w.sampleRate, (double)(w.frames - 1));
                int channel = 0;
                double loudest = -1.0;
                for (int ch = 0; ch < w.channels; ++ch)
                {
                    double energy = 0.0;
                    const double* x = w.x[(size_t)ch].data();
                    for (int64_t f = (int64_t)first; f < (int64_t)last; f += 3) energy += x[f] * x[f];
                    if (energy > loudest) { loudest = energy; channel = ch; }
                }
                const double* x = w.x[(size_t)channel].data();
                const auto fine = finePitch(x, w.frames, w.sampleRate, seedHz[(size_t)i], first, last);
                if (fine.found)
                {
                    m.periodCents = 1200.0 * std::log2(fine.hz / common);
                    m.likeness = fine.likeness; m.lagPeriods = fine.lagPeriods;
                    periodGood[(size_t)i] = fine.likeness >= 0.98 ? 1 : 0;
                }
                if (i == 0) tops[0] = partialsOf(x, w.frames, w.sampleRate, first, last);
                sounds[(size_t)i] = { x, w.frames, w.sampleRate, first, last, 0.0 };
            }
            bool allPeriod = true;
            for (int i = 0; i < count; ++i)
            {
                allPeriod = allPeriod && periodGood[(size_t)i] != 0;
                // where the file is expected against the first: by the period of the whole sound where both have a
                // clear one, else by what the program takes the two files for
                const auto& m = o.members[(size_t)i];
                const auto& m0 = o.members[0];
                sounds[(size_t)i].about = std::isfinite(m.periodCents) && std::isfinite(m0.periodCents) && m.likeness >= 0.9 && m0.likeness >= 0.9
                    ? m.periodCents - m0.periodCents : 1200.0 * std::log2(seedHz[(size_t)i] / seedHz[0]);
            }
            // 0.9.198 THE MEASURE: harmonics cut out of the sound, in every stop. Which harmonics: what
            // the program knows of the sound already - the harmonics of the pipe's pitch from the lowest that really
            // sounds upwards (lowestSoundingHarmonic and its levels of 1..16: a mixture's file names its 8' key and
            // sounds from the 3rd, 4th, 6th ...), the loudest first; behind them the other tops of the spectrum (a
            // rank that stands far from a whole multiple).
            std::vector<Partial> candidates;
            int sounding = 1;
            {
                const auto sample = toSample(wavs[0], 1.0, 69.0 + 12.0 * std::log2(seedHz[0] / 440.0));
                std::array<float, 16> levels;
                sounding = lowestSoundingHarmonic(*sample, seedHz[0], &levels);
                for (int k = sounding; k <= 16; ++k)
                    if ((double)k * seedHz[0] < 0.42 * wavs[0].sampleRate && levels[(size_t)(k - 1)] >= -50.0f)
                        candidates.push_back({ (double)k * seedHz[0], (double)levels[(size_t)(k - 1)], k });
                std::stable_sort(candidates.begin(), candidates.end(), [](const Partial& p, const Partial& q) { return p.db > q.db; });
                for (const auto& top : tops[0])
                {
                    bool numbered = false;
                    for (const auto& c : candidates) numbered = numbered || (c.number > 0 && std::abs(1200.0 * std::log2(top.hz / c.hz)) < 150.0);
                    if (!numbered) candidates.push_back(top);
                }
            }
            HarmonicResult harmonics;
            const bool byHarmonics = harmonicShifts(sounds, candidates, seedHz[0], harmonics);
            if (byHarmonics)
            {
                for (int i = 0; i < count; ++i)
                {
                    o.members[(size_t)i].partialCents = harmonics.cents[(size_t)i];
                    o.members[(size_t)i].partialSpread = harmonics.spread[(size_t)i];
                    o.members[(size_t)i].partials = harmonics.used;
                }
                o.measuredBy = "lowest sounding harmonic " + juce::String(sounding) + "; measured: " + harmonics.told;
                if (std::isfinite(harmonics.fundamentalHz))
                    o.measuredBy << "; f0 of the first file by harmonic " << harmonics.fundamentalBy << ": " << juce::String(harmonics.fundamentalHz, 4) << " Hz = "
                                 << num(1200.0 * std::log2(harmonics.fundamentalHz / seedHz[0]), 2) << " c from what the program takes it for";
                if (allPeriod)
                {
                    double disagreement = 0.0;
                    for (int i = 1; i < count; ++i)
                        disagreement = std::max(disagreement, std::abs((o.members[(size_t)i].periodCents - o.members[0].periodCents) - harmonics.cents[(size_t)i]));
                    o.disagreement = disagreement;
                }
            }
            // Where no steady harmonic can be cut out - in every band several pipes of a mixture stand close together
            // and each microphone hears another of them as the strongest - the LINES of the spectrum decide (see
            // spectrumLines): searched within 4 cents of what the bands told (without any band: within 8 cents of
            // what the program takes the files for); five lines in common at the least, standing off alike to
            // 0.15 cent, and that shift laying a quarter more lines on each other than any other.
            // 0.9.199: the lines are laid on each other in EVERY pipe - a second measure beside the harmonics, made
            // another way (0.9.198: only where no steady harmonic could be cut out). Beside steady harmonics the
            // lines are searched within a cent and a half of what those told.
            const bool goodHarmonics = byHarmonics && harmonics.steadiness < 2;
            bool byLines = false;
            {
                std::vector<double> lineCents((size_t)count, 0.0), lineSpread((size_t)count, 0.0);
                std::vector<int> lineCount((size_t)count, 0);
                std::vector<std::vector<Partial>> lines((size_t)count);
                for (int i = 0; i < count; ++i)
                    lines[(size_t)i] = spectrumLines(sounds[(size_t)i].x, sounds[(size_t)i].frames, sounds[(size_t)i].sampleRate, sounds[(size_t)i].from, sounds[(size_t)i].to);
                int fewest = (int)lines[0].size();
                bool all = lines[0].size() >= 5;
                for (int i = 1; i < count && all; ++i)
                {
                    double margin = 0.0;
                    all = lineShift(lines[0], lines[(size_t)i], byHarmonics ? harmonics.cents[(size_t)i] : sounds[(size_t)i].about,
                                    goodHarmonics ? 1.5 : (byHarmonics ? 4.0 : 8.0),
                                    lineCents[(size_t)i], lineCount[(size_t)i], lineSpread[(size_t)i], margin)
                          && lineSpread[(size_t)i] <= 0.15 && margin >= 1.25;
                    fewest = std::min(fewest, lineCount[(size_t)i]);
                }
                if (all)
                {
                    byLines = true;
                    lineCount[0] = fewest;
                    for (int i = 0; i < count; ++i)
                    {
                        o.members[(size_t)i].lineCents = lineCents[(size_t)i];
                        o.members[(size_t)i].lineSpread = lineSpread[(size_t)i];
                        o.members[(size_t)i].lines = lineCount[(size_t)i];
                    }
                    o.measuredBy << (o.measuredBy.isNotEmpty() ? "; " : "") << fewest << " line(s) of the spectrum in common";
                }
            }
            if (!byHarmonics && !byLines && !allPeriod)
            {
                leftUncertain("no harmonic of it can be cut out and measured in every perspective, its spectrum has no five lines in common, and its whole sound has no steady period ("
                              + juce::String(harmonics.examined) + " harmonic(s) tried: " + harmonics.trace.joinIntoString("; ") + ")");
                return;
            }
            // THE MEASURES TOGETHER (the user: "so that several measurements give something extremely precise"). Each
            // file against the first: by the harmonics cut out (their mean and how far it is known: their scatter,
            // and what a band tells at its place - 0.006 Hz a steady band, 0.012 Hz a fairly steady one) and by the
            // lines (their middle, its scatter over the root of their number). Where the two agree within three
            // times what they can tell (a tenth of a cent at the least), the mean of both by their certainty. Where
            // they contradict each other, the period of the whole sound - the third measure, right nearly always and
            // a cent wrong now and then (measured: Leens' Trumpet 038-D), so never part of the mean - says which one.
            const bool usePeriod = !byHarmonics && !byLines;
            const double bandTells = goodHarmonics ? 1731.0 * (harmonics.steadiness == 0 ? 0.006 : 0.012) / std::max(8.0, harmonics.middleHz) : 0.0;
            bool together = false, contradiction = false;
            for (int i = 0; i < count; ++i)
            {
                auto& m = o.members[(size_t)i];
                const double byBands = byHarmonics ? harmonics.cents[(size_t)i] : nanValue();
                const double bandError = goodHarmonics ? std::max(harmonics.error[(size_t)i], bandTells) : 1.0e9;
                const double byLine = byLines ? m.lineCents : nanValue();
                const double lineError = byLines ? std::max(0.01, 1.5 * m.lineSpread / std::sqrt((double)juce::jmax(1, m.lines))) : 1.0e9;
                if (usePeriod) { m.value = m.periodCents; m.error = 0.1; continue; }
                if (i == 0) { m.value = 0.0; m.error = 0.0; continue; }
                if (goodHarmonics && byLines)
                {
                    const double apart = std::abs(byBands - byLine);
                    if (apart <= std::max(0.1, 3.0 * (bandError + lineError)))
                    {
                        const double wb = 1.0 / (bandError * bandError), wl = 1.0 / (lineError * lineError);
                        m.value = (byBands * wb + byLine * wl) / (wb + wl);
                        m.error = 1.0 / std::sqrt(wb + wl);
                        together = true;
                    }
                    else
                    {
                        contradiction = true;
                        const auto& m0 = o.members[0];
                        const bool period = std::isfinite(m.periodCents) && std::isfinite(m0.periodCents) && m.likeness >= 0.98 && m0.likeness >= 0.98;
                        const double byPeriod = period ? m.periodCents - m0.periodCents : nanValue();
                        const bool bands = period ? std::abs(byBands - byPeriod) <= std::abs(byLine - byPeriod) : bandError <= lineError;
                        m.value = bands ? byBands : byLine;
                        m.error = std::max(bands ? bandError : lineError, 0.25 * apart);
                        o.notes.add(stops[(size_t)u.stop].name + " " + u.name + ", file " + juce::String(i + 1) + ": by its harmonics " + num(byBands, 2) + " c, by its lines " + num(byLine, 2)
                                    + " c against the first" + (period ? ", by the period of the whole sound " + num(byPeriod, 2) + " c" : juce::String()) + " - " + (bands ? "the harmonics" : "the lines") + " taken");
                    }
                }
                else if (goodHarmonics) { m.value = byBands; m.error = bandError; }
                else if (byLines) { m.value = byLine; m.error = lineError; }
                else
                {
                    // unsteady bands alone and no one shift of the lines: believed only when two bands say the same
                    m.value = byBands;
                    m.error = harmonics.used >= 2 && harmonics.spread[(size_t)i] <= 0.1 ? 0.1 : 1.0e9;
                }
            }
            o.method = usePeriod ? "period of the whole sound"
                     : (goodHarmonics && byLines ? (contradiction && !together ? "harmonics against lines" : (harmonics.steadiness == 0 ? "harmonics + lines" : "harmonics (fairly steady) + lines"))
                        : (goodHarmonics ? (harmonics.steadiness == 0 ? "harmonics" : "harmonics (fairly steady)") : (byLines ? "lines of the spectrum" : "harmonics (UNSTEADY)")));

            // Where most of them stand. Of two places with as many files the one whose file the program believes
            // by its own smpl chunk (the chunk says what the file sounds at) is taken, then the first.
            auto honest = [&](int i) { return u.members[(size_t)i].source == 0 && wavs[(size_t)i].hasSmpl; };
            int centre = -1, most = 0;
            for (int i = 0; i < count; ++i)
            {
                int near_ = 0;
                for (int j = 0; j < count; ++j) if (std::abs(o.members[(size_t)j].value - o.members[(size_t)i].value) < limit) ++near_;
                const bool better = near_ > most
                    || (near_ == most && centre >= 0 && honest(i) && !honest(centre) && std::abs(o.members[(size_t)i].value - o.members[(size_t)centre].value) >= limit);
                if (better) { most = near_; centre = i; }
            }
            std::vector<double> inside;
            for (int j = 0; j < count; ++j) if (std::abs(o.members[(size_t)j].value - o.members[(size_t)centre].value) < limit) inside.push_back(o.members[(size_t)j].value);
            std::sort(inside.begin(), inside.end());
            o.reference = inside.size() % 2 == 1 ? inside[inside.size() / 2] : 0.5 * (inside[inside.size() / 2 - 1] + inside[inside.size() / 2]);
            for (int i = 0; i < count; ++i)
            {
                auto& m = o.members[(size_t)i];
                m.fromReference = m.value - o.reference;
                m.agrees = std::abs(m.fromReference) < limit;
                if (m.agrees) ++o.agreeing;
            }
            o.noMajority = o.agreeing * 2 <= count;
            // The smpl chunk most of the agreeing files carry: the chunk of every file of this pipe from now on.
            double anchor = nanValue();
            {
                int bestVotes = 0;
                for (int i = 0; i < count; ++i)
                {
                    if (!o.members[(size_t)i].agrees || !wavs[(size_t)i].hasSmpl) continue;
                    int votes = 0;
                    for (int j = 0; j < count; ++j)
                        if (o.members[(size_t)j].agrees && wavs[(size_t)j].hasSmpl && std::abs(wavs[(size_t)j].pitch() - wavs[(size_t)i].pitch()) * 100.0 < 0.02) ++votes;
                    if (votes > bestVotes) { bestVotes = votes; anchor = wavs[(size_t)i].pitch(); }
                }
            }

            // 0.9.199 THE MEASURING PASS ENDS HERE: what is to be done with every file is decided, nothing is written
            // yet (the layers of a key are brought together between the two passes). A file that stands off IS
            // moved - unless it stands off by less than three times what its measure can tell (a deep pipe whose
            // lowest harmonics alone could be measured; unsteady bands that two of them do not confirm).
            {
                std::vector<double> others;
                for (int i = 1; i < count; ++i) others.push_back(o.members[(size_t)i].error);
                std::sort(others.begin(), others.end());
                const double errorOfFirst = others.empty() ? 0.0 : others[others.size() / 2];
                for (int i = 0; i < count; ++i)
                {
                    auto& m = o.members[(size_t)i];
                    m.soundHz = periodGood[(size_t)i] != 0 ? common * std::pow(2.0, m.periodCents / 1200.0) : seedHz[(size_t)i];
                    if (m.agrees) continue;
                    const double tells = usePeriod ? 0.0 : (i == 0 ? errorOfFirst : m.error);
                    if (std::abs(m.fromReference) < std::max(limit, 3.0 * tells))
                    {
                        m.doubtful = true;
                        m.note = "stands " + num(m.fromReference, 2) + " c off, "
                               + (tells > 1.0e8 ? juce::String("measured by unsteady harmonics alone (several pipes stand close together in every band cut out, and the lines of its spectrum gave no one shift)")
                                                : "which its measure cannot tell here (+-" + num(tells, 2) + " c; " + o.method
                                                  + (goodHarmonics ? " around " + juce::String(juce::roundToInt(harmonics.middleHz)) + " Hz" : juce::String()) + ")")
                               + ": left as it is";
                    }
                    else m.move = true;
                }
            }
            o.anchor = anchor;
            // THE PIPE BY ITS SOUND, for its smpl chunk - IN THE CHUNK'S OWN TERMS (the user: "the chunk of a mixture
            // may name the lowest harmonic that really sounds - never retune blindly by a twelfth or a tenth"): the
            // harmonics measured are numbered against what the program takes the file for, which is the chunk's
            // pitch, so "harmonic k / k" is the pitch the chunk names whatever that is - the 8' of the key or the
            // rank that sounds. The lowest harmonic that sounds decides (the rule of the releases, 0.9.144); every
            // higher one that stands with it within half a cent - the same pipe's own overtones - is taken into the
            // mean with it (by the square of its frequency); a rank that stands elsewhere is left out.
            o.seedSemis = 69.0 + 12.0 * std::log2(seedHz[0] / 440.0);
            if (byHarmonics)
            {
                int best = 3;
                for (const auto& row : harmonics.rows) if (row.number > 0) best = std::min(best, row.kind);
                struct Told { int number; double cents, hz; };
                std::vector<Told> told;
                for (const auto& row : harmonics.rows)
                {
                    if (row.number <= 0 || row.kind != best) continue;
                    double mean = 0.0;
                    for (int i = 0; i < count; ++i) mean += row.cents[(size_t)i] - o.members[(size_t)i].value;
                    told.push_back({ row.number, 1200.0 * std::log2(row.firstHz / ((double)row.number * seedHz[0])) + mean / (double)count + o.reference, row.firstHz });
                }
                if (!told.empty())
                {
                    std::sort(told.begin(), told.end(), [](const Told& a, const Told& b) { return a.number < b.number; });
                    const auto lowest = told.front();
                    double sum = 0.0, weights = 0.0, squares = 0.0, place = 0.0;
                    int n = 0;
                    for (const auto& t : told)
                        if (std::abs(t.cents - lowest.cents) <= 0.5) { sum += t.cents * t.hz * t.hz; weights += t.hz * t.hz; place += t.hz * t.hz * t.hz; ++n; }
                    const double pitch = sum / weights;
                    for (const auto& t : told)
                        if (std::abs(t.cents - lowest.cents) <= 0.5) squares += (t.cents - pitch) * (t.cents - pitch) * t.hz * t.hz;
                    o.pitchCents = pitch; o.pitchBy = lowest.number; o.pitchHarmonics = n;
                    const double tells = 1731.0 * (best == 0 ? 0.006 : 0.012) / std::max(8.0, place / weights);
                    o.pitchError = best >= 2 ? 1.0 : std::max(tells, n >= 2 ? std::sqrt(squares / weights / (double)(n - 1)) : 0.0);
                    o.lowHz = (double)lowest.number * seedHz[0] * std::pow(2.0, pitch / 1200.0);
                }
            }
            // The chunk of every file of the pipe from now on: the one most of the agreeing files carry - or, where
            // that one stands chunkCents (a quarter of a cent) or more off the sound, and more than three times what
            // the sound's measure can tell, the sound's. A chunk more than 60 cents from the sound in its own terms
            // names something the measure did not find: left.
            o.newChunk = anchor;
            if (std::isfinite(o.pitchCents))
            {
                const double bySound = o.seedSemis + o.pitchCents / 100.0;
                if (!std::isfinite(anchor)) { o.newChunk = bySound; o.chunkBySound = true; }
                else
                {
                    const double off = (bySound - anchor) * 100.0;
                    if (std::abs(off) >= chunkLimit && std::abs(off) >= 3.0 * o.pitchError)
                    {
                        if (std::abs(off) < 60.0) { o.newChunk = bySound; o.chunkBySound = true; }
                        else o.notes.add(stops[(size_t)u.stop].name + " " + u.name + ": its smpl chunk stands " + num(off, 1) + " c from the sound measured in its own terms - not clear what it names, left");
                    }
                }
            }
            o.done = true;
        }
        catch (const std::exception& e) { o.error = u.name + " of " + stops[(size_t)u.stop].name + ": " + e.what(); }
        catch (...) { o.error = u.name + " of " + stops[(size_t)u.stop].name + ": failed"; }
        report(u.name);
    }, threads);

    //--------------------------------------------------------------------------
    // 0.9.199 THE LAYERS OF A KEY BROUGHT TO ITS PLAIN FILE (alignLayers; the user: "the reference is always the
    // resynthesised one, it has exact harmonics"). The plain file of a key (velocity layer 0; of several takes the one
    // with the shortest name) is the reference; every velocity layer of that key is moved - all its perspectives by
    // the same cents - so that the LOWEST HARMONIC THAT SOUNDS in the plain file stands at the same place in it. A
    // recorded layer's band there may hold several pipes: each perspective is measured and the middle one taken.
    // THE RELEASES of such a key lie under the plain file's name and are the recorded layer's: they go exactly as
    // the recorded layer of their perspective, and take the plain file's chunk (see below).
    if (options.alignLayers && !cancel.load())
    {
        struct Key { int reference = -1; std::vector<int> layers; };
        std::map<juce::String, Key> keys;
        for (int index = 0; index < (int)work.size(); ++index)
        {
            const auto& u = units[(size_t)work[(size_t)index]];
            const auto& o = outs[(size_t)index];
            if (!o.done || o.uncertain || u.members.empty() || u.members.front().note < 0) continue;
            auto& key = keys[juce::String(u.stop) + "|" + juce::String(u.members.front().note)];
            if (u.members.front().layer > 0) key.layers.push_back(index);
            else if (key.reference < 0 || u.name.length() < units[(size_t)work[(size_t)key.reference]].name.length()) key.reference = index;
        }
        std::vector<Key> tasks;
        for (const auto& [name, key] : keys)
            if (key.reference >= 0 && std::isfinite(outs[(size_t)key.reference].lowHz)) tasks.push_back(key);

        // The place of the strongest line near aboutHz in a file between two times; precise = that band cut out and
        // measured by its period. False when no line stands there (12 dB above what lies around it).
        auto bandAt = [&](const juce::File& file, double fromSeconds, double toSeconds, double aboutHz, double reachCents, bool precise, double& hz, double& resolutionCents)
        {
            Wav w;
            juce::String error;
            if (!readWav(file, w, error) || w.channels < 1) return false;
            const double first = fromSeconds * w.sampleRate, last = std::min(toSeconds * w.sampleRate, (double)(w.frames - 1));
            if (last - first < 0.1 * w.sampleRate) return false;
            int channel = 0;
            double loudest = -1.0;
            for (int ch = 0; ch < w.channels; ++ch)
            {
                double energy = 0.0;
                const double* c = w.x[(size_t)ch].data();
                for (int64_t f = (int64_t)first; f < (int64_t)last; f += 3) energy += c[f] * c[f];
                if (energy > loudest) { loudest = energy; channel = ch; }
            }
            const double* x = w.x[(size_t)channel].data();
            Spectrum s;
            if (!spectrumOf(x, w.frames, w.sampleRate, first, last, s)) return false;
            const double top = strongestNear(s, aboutHz, reachCents);
            if (!std::isfinite(top)) return false;
            const int half = (1 << s.order) / 2;
            const double binHz = s.sampleRate / (double)(2 * half);
            auto power = [&](int k) { const double re = s.bins[(size_t)k * 2], im = s.bins[(size_t)k * 2 + 1]; return re * re + im * im; };
            const int at = juce::jlimit(1, half - 1, (int)std::round(top / binHz));
            std::vector<double> around;
            for (const double side : { -1.0, 1.0 })
                for (int k = (int)(top * std::pow(2.0, side * 20.0 / 1200.0) / binHz); k > 0 && k < half && std::abs(1200.0 * std::log2((double)k * binHz / top)) <= 150.0; k += (int)side)
                    around.push_back(power(k));
            if (around.size() < 6) return false;
            std::sort(around.begin(), around.end());
            if (power(at) < 15.8 * around[around.size() / 2]) return false;
            resolutionCents = 1200.0 * std::log2(1.0 + s.sampleRate / (double)s.length / top);
            hz = top;
            if (precise)
            {
                juce::dsp::FFT fft(s.order);
                std::vector<float> scratch;
                BandTone tone;
                cutBand(s, fft, top, scratch, first, last, std::max(0.03, 8.0 / std::max(8.0, aboutHz)), tone);
                if (tone.ok)
                {
                    const auto fine = finePitch(tone.y.data(), (int64_t)tone.y.size(), w.sampleRate, top, tone.from, tone.to, 32768, 256, std::max(1.0, 0.5 * resolutionCents));
                    if (fine.found && fine.likeness >= 0.5) hz = fine.hz;
                }
            }
            return true;
        };

        parallelFor((int)tasks.size(), [&](int taskIndex, int)
        {
            if (cancel.load()) return;
            const auto& key = tasks[(size_t)taskIndex];
            const auto& ref = outs[(size_t)key.reference];
            const auto& refUnit = units[(size_t)work[(size_t)key.reference]];
            try
            {
                for (const int layerIndex : key.layers)
                {
                    auto& lo = outs[(size_t)layerIndex];
                    const auto& lu = units[(size_t)work[(size_t)layerIndex]];
                    std::vector<double> stands;
                    for (size_t p = 0; p < lu.members.size(); ++p)
                    {
                        double hz = 0.0, resolution = 0.0;
                        if (bandAt(lu.members[p].file, lo.heldFrom, lo.heldTo, ref.lowHz, 60.0, true, hz, resolution))
                            stands.push_back(1200.0 * std::log2(hz / ref.lowHz) - lo.members[p].fromReference);
                    }
                    if (stands.empty() || stands.size() * 2 < lu.members.size())
                    {
                        lo.layerNote = "not brought to " + refUnit.name + ": the lowest harmonic that sounds there (" + juce::String(ref.lowHz, 2) + " Hz) was not found in it";
                        continue;
                    }
                    std::sort(stands.begin(), stands.end());
                    const double middle = stands.size() % 2 == 1 ? stands[stands.size() / 2] : 0.5 * (stands[stands.size() / 2 - 1] + stands[stands.size() / 2]);
                    // The perspectives of a layer are one take at one pitch by now: they must say the same. Where they
                    // do not (measured: Leens' 059-B, -0.33 .. 1.34 c - ten lines within six cents around that
                    // harmonic, each microphone hearing another as the strongest), the band tells nothing: the layer
                    // stays where it is, and its releases go with the attack of their name.
                    if (stands.back() - stands.front() > std::max(0.5, 0.25 * std::abs(middle)))
                    {
                        lo.layerNote = "not brought to " + refUnit.name + ": its perspectives do not say the same of where it stands (" + num(stands.front(), 2) + " .. " + num(stands.back(), 2)
                                     + " c; several pipes stand close together around " + juce::String(ref.lowHz, 1) + " Hz)";
                        continue;
                    }
                    lo.layerKnown = true;
                    lo.layerStands = middle;
                    if (std::abs(middle) >= layerLimit && std::abs(middle) <= 60.0)
                    {
                        lo.layerShift = -middle;
                        lo.layerTo = refUnit.name;
                        lo.layerNote = "brought to " + refUnit.name + " by its lowest sounding harmonic (" + juce::String(ref.lowHz, 2) + " Hz): " + (middle < 0.0 ? "+" : "") + num(-middle, 2)
                                     + " c (" + juce::String((int)stands.size()) + " perspective(s) measured, " + num(stands.front(), 2) + " .. " + num(stands.back(), 2) + " c)";
                    }
                    else lo.layerNote = std::abs(middle) < layerLimit ? "stands with " + refUnit.name + " (" + num(middle, 2) + " c)"
                                                                 : "NOT brought to " + refUnit.name + ": it stands " + num(middle, 1) + " c from it - not the same harmonic";
                }
                // THE RELEASES of the plain file go as the RECORDED layer of their perspective: in a key that has a
                // velocity layer the plain file is the resynthesised one, and the releases under its name are the
                // recording's - the same pipes as the recorded layer. They are not read themselves: the first
                // build read each release's lowest harmonic from a short spectrum and got anything up to 50 cents
                // (a decaying reverberant sound of a fifth of a second; Leens' pedal: 615 of 780 releases "off").
                // A key without a velocity layer: every release goes with the attack of its name, as ever.
                int recorded = -1;
                for (const int layerIndex : key.layers)
                    if (outs[(size_t)layerIndex].layerKnown && (recorded < 0 || units[(size_t)work[(size_t)layerIndex]].members.front().layer < units[(size_t)work[(size_t)recorded]].members.front().layer))
                        recorded = layerIndex;
                if (recorded >= 0)
                {
                    const auto& ro = outs[(size_t)recorded];
                    const auto& ru = units[(size_t)work[(size_t)recorded]];
                    auto& wo = outs[(size_t)key.reference];
                    for (size_t p = 0; p < refUnit.members.size(); ++p)
                    {
                        const auto& member = refUnit.members[p];
                        auto& m = wo.members[p];
                        if (member.releases.empty()) continue;
                        for (size_t q = 0; q < ru.members.size(); ++q)
                            if (ru.members[q].rank == member.rank)
                            {
                                m.releaseShift.assign(member.releases.size(), (ro.members[q].move ? -ro.members[q].fromReference : 0.0) + ro.layerShift);
                                m.releaseHow.clear();
                                for (size_t ri = 0; ri < member.releases.size(); ++ri) m.releaseHow.add("as " + ru.name + ", the recorded layer of its key");
                                break;
                            }
                    }
                }
            }
            catch (...) {}
        }, threads);
    }

    //--------------------------------------------------------------------------
    // THE WRITING PASS (0.9.199: apart from the measuring; each file is read once more).
    finished.store(0);
    parallelFor((int)work.size(), [&](int index, int)
    {
        if (cancel.load()) return;
        const auto& u = units[(size_t)work[(size_t)index]];
        auto& o = outs[(size_t)index];
        if (!o.done || o.uncertain || o.error.isNotEmpty()) return;
        const int count = (int)u.members.size();
        try
        {
            juce::String error;
            // the layer's chunk goes with the layer: after the move it sounds layerShift higher
            const double anchor = std::isfinite(o.newChunk) ? o.newChunk + o.layerShift / 100.0 : nanValue();
            for (int i = 0; i < count; ++i)
            {
                auto& m = o.members[(size_t)i];
                const double shift = (m.move ? -m.fromReference : 0.0) + o.layerShift;
                const bool resample = m.move || o.layerShift != 0.0;
                const bool ownReleases = !m.releaseShift.empty();
                // 0.9.201: a file that is not resampled gets its pipe's chunk only when its own stands chunkLimit or
                // more from it - but where the pipe's chunk is set anew (by the sound, or with its layer) every file
                // of the pipe takes it, so that the perspectives name one pitch.
                const double chunkFrom = (o.chunkBySound || o.layerShift != 0.0) ? 0.05 : chunkLimit;
                const bool chunkOff = std::isfinite(anchor) && (std::isnan(m.chunk) || std::abs(m.chunk - anchor) * 100.0 >= chunkFrom);
                if (!resample && !chunkOff && !ownReleases) continue;                 // at its place: nothing of it is written
                Wav in;
                if (!readWav(u.members[(size_t)i].file, in, error)) { o.notes.add("NOT WRITTEN: " + u.members[(size_t)i].file.getFullPathName() + " - " + error); continue; }
                const double ratio = std::pow(2.0, shift / 1200.0);
                Wav out;
                if (resample) retuneWav(in, ratio, m.soundHz, true, out, m.fits, options.loopCents);
                else out = in;
                const double newChunk = std::isfinite(anchor) ? anchor : (in.hasSmpl ? in.pitch() + shift / 100.0 : nanValue());
                if (std::isfinite(newChunk)) out.setPitch(newChunk);
                std::vector<std::pair<juce::File, Wav>> releases;
                for (size_t ri = 0; ri < u.members[(size_t)i].releases.size(); ++ri)
                {
                    const auto& file = u.members[(size_t)i].releases[ri];
                    Wav rin;
                    if (!readWav(file, rin, error)) { o.notes.add("Left as it is: " + file.getFullPathName() + " - " + error); continue; }
                    // alignLayers: a release found to belong to a recording of its key goes as that one, and then
                    // names what its attack names; else as the attack of its name, its chunk keeping its distance
                    const bool own = ownReleases && std::isfinite(m.releaseShift[ri]);
                    const double releaseShift = own ? m.releaseShift[ri] : shift;
                    const bool releaseMoves = own ? std::abs(releaseShift) > 1.0e-9 : resample;
                    const double releaseChunk = std::isfinite(newChunk) ? (own ? newChunk : newChunk + (rin.hasSmpl && in.hasSmpl ? rin.pitch() - in.pitch() : 0.0)) : nanValue();
                    // a release that goes with its attack changes its chunk when the attack does (the same cents);
                    // one that belongs to a recorded layer and is not moved: only from chunkLimit on (0.9.201)
                    const bool attackWritten = resample || chunkOff;
                    const double releaseFrom = (own || !attackWritten) ? chunkLimit : 0.05;
                    const bool changes = releaseMoves || (std::isfinite(releaseChunk) && (!rin.hasSmpl || std::abs(rin.pitch() - releaseChunk) * 100.0 >= releaseFrom));
                    if (!changes) continue;
                    ReleaseOut ro;
                    ro.file = file; ro.chunkBefore = rin.pitch(); ro.framesIn = rin.frames;
                    ro.shift = releaseMoves ? releaseShift : 0.0;
                    if (own) ro.how = m.releaseHow[(int)ri];
                    Wav rout;
                    std::vector<Fit> none;
                    if (releaseMoves) retuneWav(rin, std::pow(2.0, releaseShift / 1200.0), 0.0, false, rout, none);
                    else rout = rin;
                    if (releaseMoves && !resample && rout.peak() > overs) rout.scale(repairedPeak / rout.peak());   // its attack is not written: the release alone
                    if (std::isfinite(releaseChunk)) rout.setPitch(releaseChunk);
                    ro.chunkAfter = rout.pitch(); ro.framesOut = rout.frames;
                    m.releases.push_back(ro);
                    releases.emplace_back(file, std::move(rout));
                }
                if (resample)
                {
                    double peak = out.peak();
                    for (const auto& rel : releases) peak = std::max(peak, rel.second.peak());
                    if (peak > overs)
                    {
                        const double gain = repairedPeak / peak;
                        out.scale(gain);
                        for (auto& rel : releases) rel.second.scale(gain);
                        m.repairedDb = toDb(gain);
                    }
                }
                m.action = resample ? 1 : (chunkOff ? 2 : 0);
                m.shift = shift; m.newChunk = newChunk;
                if (resample) { m.framesOut = out.frames; m.loopsOut = (int)out.loops.size(); }
                if (options.write)
                {
                    if ((resample || chunkOff) && !writeWav(u.members[(size_t)i].file, out, error)) { o.notes.add("NOT WRITTEN: " + error); m.note = "NOT WRITTEN"; continue; }
                    for (const auto& rel : releases)
                        if (!writeWav(rel.first, rel.second, error)) o.notes.add("NOT WRITTEN: " + error);
                }
            }
        }
        catch (const std::exception& e) { o.error = u.name + " of " + stops[(size_t)u.stop].name + ": " + e.what(); }
        catch (...) { o.error = u.name + " of " + stops[(size_t)u.stop].name + ": failed"; }
        report(u.name);
    }, threads);
    result.cancelled = cancel.load();

    //--------------------------------------------------------------------------
    // The report.
    struct StopSum
    {
        int pipes = 0, files = 0, chunks = 0, uncertain = 0, noMajority = 0;
        std::map<juce::String, std::vector<double>> moved;   // perspective -> the shifts of its resampled files
    };
    std::vector<StopSum> sums(stops.size());
    juce::StringArray fileLines, loopLines, movedList, chunkList, noMajorityList, uncertainList, differList, doubtList, lost, rounded, worse, repaired;
    juce::StringArray releaseList, layerList, soundChunkList;      // 0.9.199
    // 0.9.201 THE REPORT A PERSON READS (retune.txt; the user: "the logs are unreadable for a human"): a stop on a
    // line of its own, under it the pipes something is done with in one column, what is done on the same line.
    // The long lists of before are in details.txt, every measured figure in files.csv.
    struct PipeLine { juce::String pipe, what; };
    std::vector<std::vector<PipeLine>> pipeLines(stops.size());
    int writtenAttacks[3] = { 0, 0, 0 }, writtenReleases[3] = { 0, 0, 0 };      // 0 a perspective moved, 1 a layer brought to its plain file, 2 the chunk alone
    auto signedCents = [&](double cents) { return juce::String(cents >= 0.0 ? "+" : "") + num(cents, 2) + " c"; };
    fileLines.add("stop;perspective;folder;file;kind;key;smpl chunk;pitch the program takes;sound by the period (cents from the pipe's first file as the program takes it);likeness;lag (periods);"
        "harmonics against the first perspective (cents);harmonics measured;spread of the harmonics (cents);measure taken;from the reference (cents);action;shift (cents);new smpl chunk;"
        "frames before;frames after;loops before;loops after;level repaired (dB);note;"
        "lines of the spectrum against the first perspective (cents);lines in common;what the measure tells (+- cents);the pipe by its sound (MIDI semitones, in the chunk's own terms);"
        "lowest harmonic of the chunk's pitch that sounds;harmonics that stand with it;what that tells (+- cents);layer against its key's plain file (cents);layer");
    loopLines.add("folder;file;kind;loop;start before;end before;period measured (frames);start after;end after;how;pitch deviation inside (cents);seam before (dB);seam at the true period (dB);seam after (dB)");
    for (size_t wi = 0; wi < work.size(); ++wi)
    {
        const auto& u = units[(size_t)work[wi]];
        const auto& o = outs[wi];
        auto& sum = sums[(size_t)u.stop];
        const auto& stopName = stops[(size_t)u.stop].name;
        const auto pipeName = u.name.upToLastOccurrenceOf(".", false, false).isNotEmpty() ? u.name.upToLastOccurrenceOf(".", false, false) : u.name;
        if (o.error.isNotEmpty()) { notes.add("FAILED: " + o.error); ++result.failed; pipeLines[(size_t)u.stop].push_back({ pipeName, "FAILED - " + o.error }); continue; }
        if (!o.done) continue;
        for (const auto& n : o.notes) notes.add(n);
        ++sum.pipes; ++result.pipesCompared;
        juce::StringArray did;                       // 0.9.201: what is done with this pipe, for the readable report
        int pipeAttacks = 0, pipeReleases = 0, loopsLostHere = 0, loopsWorseHere = 0;
        double ownReleaseLow = 1.0e9, ownReleaseHigh = -1.0e9;
        juce::String ownReleaseAs;
        juce::String where;
        for (size_t i = 0; i < u.members.size(); ++i)
            where << (i == 0 ? "" : ", ") << (plan.ranks[(size_t)u.members[i].rank].perspective.isNotEmpty() ? plan.ranks[(size_t)u.members[i].rank].perspective : juce::String("default"))
                  << " " << (std::isnan(o.members[i].fromReference) ? juce::String("?") : (o.members[i].fromReference >= 0.0 ? "+" : "") + num(o.members[i].fromReference, 2));
        if (o.uncertain)
        {
            ++sum.uncertain; ++result.uncertain;
            uncertainList.add(stopName + " " + u.name + ": " + o.why);
            did.add("NOT MEASURED SURELY - left as it is");
        }
        else
        {
            if (o.noMajority) { ++sum.noMajority; noMajorityList.add(stopName + " " + u.name + ": " + where + " c (" + o.method + ")"); did.add("NO MAJORITY among its perspectives (" + where + " c) - LOOK AT IT"); }
            if (o.layerShift != 0.0) did.add("layer " + signedCents(o.layerShift) + " to " + o.layerTo.upToLastOccurrenceOf(".", false, false));
            else if (o.layerNote.startsWith("not brought")) did.add("layer not brought to its plain file: its perspectives disagree");
            else if (o.layerNote.startsWith("NOT brought")) did.add("layer not brought to its plain file: " + num(o.layerStands, 1) + " c from it");
            if (o.chunkBySound)
            {
                // a layer that is moved takes its chunk along: what the line names is where the chunk ends against
                // where it was, and only when that is worth a word
                const double chunkMoves = std::isfinite(o.anchor) ? (o.newChunk - o.anchor) * 100.0 + o.layerShift : 0.0;
                if (!std::isfinite(o.anchor)) did.add("chunk set (by the sound)");
                else if (o.layerShift == 0.0 || std::abs(chunkMoves) >= chunkLimit) did.add("chunk " + signedCents(chunkMoves) + " (by the sound)");
                ++result.chunksBySound;
                soundChunkList.add(stopName + " " + u.name + ": " + (std::isfinite(o.anchor) ? num(o.anchor, 5) : juce::String("none")) + " -> " + num(o.newChunk, 5)
                                   + (std::isfinite(o.anchor) ? " (" + num((o.newChunk - o.anchor) * 100.0, 2) + " c" : juce::String(" (")) + "; by harmonic " + juce::String(o.pitchBy)
                                   + " of what the chunk names" + (o.pitchHarmonics > 1 ? " and " + juce::String(o.pitchHarmonics - 1) + " more that stand with it" : juce::String())
                                   + ", +-" + num(o.pitchError, 2) + " c)");
            }
            if (o.layerShift != 0.0) { ++result.layersAligned; layerList.add(stopName + " " + u.name + ": " + o.layerNote); }
            else if (o.layerNote.startsWith("NOT") || o.layerNote.startsWith("not")) layerList.add(stopName + " " + u.name + ": " + o.layerNote);
            if (std::isfinite(o.disagreement) && o.disagreement > 0.3) differList.add(stopName + " " + u.name + ": " + num(o.disagreement, 2) + " c (taken: " + o.method + ")");
        }
        for (size_t i = 0; i < u.members.size(); ++i)
        {
            const auto& member = u.members[i];
            const auto& m = o.members[i];
            const auto& r = plan.ranks[(size_t)member.rank];
            const auto perspective = r.perspective.isNotEmpty() ? r.perspective : juce::String("default");
            const auto path = member.file.getFullPathName();
            ++sum.files; ++result.filesMeasured;
            juce::String action = o.uncertain ? "left (not measured surely)" : (m.action == 1 ? "resampled" : (m.action == 2 ? "smpl chunk alone" : "stays as it is"));
            if (m.action == 1)
            {
                ++result.attacks;
                ++pipeAttacks; ++writtenAttacks[o.layerShift != 0.0 ? 1 : 0];
                if (o.layerShift == 0.0) did.add(perspective + " " + signedCents(m.shift));
                else if (m.move) did.add(perspective + " " + signedCents(m.shift) + " in all");
                sum.moved[perspective].push_back(m.shift);
                movedList.add(path + ": " + (m.shift >= 0.0 ? "+" : "") + num(m.shift, 2) + " c (" + o.method + "; " + juce::String(o.agreeing) + " of " + juce::String((int)u.members.size()) + " perspectives agree)" + (m.note.isNotEmpty() ? " - " + m.note : juce::String()));
                if (m.repairedDb != 0.0) { ++result.repaired; repaired.add(path + ": " + num(m.repairedDb, 2) + " dB (with its releases)"); }
            }
            else if (m.action == 2)
            {
                ++result.chunksOnly; ++sum.chunks;
                ++pipeAttacks; ++writtenAttacks[2];
                if (!o.chunkBySound) did.add(perspective + (std::isfinite(m.chunk) ? " chunk " + signedCents((m.newChunk - m.chunk) * 100.0) + " (to its pipe's)" : juce::String(" chunk set (it had none)")));
                chunkList.add(path + ": " + num(m.chunk, 5) + " -> " + num(m.newChunk, 5));
            }
            else ++result.unchanged;
            if (m.doubtful)
            {
                doubtList.add(path + ": " + m.note);
                did.add(perspective + " stands " + signedCents(m.fromReference) + " off - less than its measure can tell" + (m.error < 1.0e8 ? " (+-" + num(m.error, 2) + " c)" : juce::String()) + ", left");
            }
            if (m.note == "NOT WRITTEN") did.add(perspective + " NOT WRITTEN");
            fileLines.add(csv(stopName) + ";" + csv(perspective) + ";" + csv(r.folder.getFullPathName()) + ";" + csv(member.file.getFileName()) + ";attack;" + juce::String(member.note)
                + ";" + num(m.chunk, 5) + ";" + num(member.pitch, 5) + ";" + num(m.periodCents, 3) + ";" + (m.lagPeriods > 0 ? num(m.likeness, 5) : juce::String()) + ";" + (m.lagPeriods > 0 ? juce::String(m.lagPeriods) : juce::String())
                + ";" + num(m.partialCents, 3) + ";" + juce::String(m.partials) + ";" + num(m.partialSpread, 3) + ";" + o.method + ";" + num(m.fromReference, 3) + ";" + action
                + ";" + (m.action == 1 ? num(m.shift, 3) : juce::String()) + ";" + (m.action != 0 ? num(m.newChunk, 5) : juce::String()) + ";" + juce::String(m.framesIn) + ";" + juce::String(m.framesOut)
                + ";" + juce::String(m.loopsIn) + ";" + juce::String(m.loopsOut) + ";" + (m.repairedDb != 0.0 ? num(m.repairedDb, 2) : juce::String())
                + ";" + csv(o.uncertain ? o.why : (m.note.isNotEmpty() ? m.note : (i == 0 ? o.measuredBy : juce::String())))
                // 0.9.199, after the columns of 0.9.197
                + ";" + num(m.lineCents, 3) + ";" + (m.lines > 0 ? juce::String(m.lines) : juce::String()) + ";" + (m.error < 1.0e8 ? num(m.error, 3) : juce::String("-"))
                + ";" + (std::isfinite(o.pitchCents) ? num(o.seedSemis + o.pitchCents / 100.0, 5) : juce::String()) + ";" + (o.pitchBy > 0 ? juce::String(o.pitchBy) : juce::String())
                + ";" + (o.pitchHarmonics > 0 ? juce::String(o.pitchHarmonics) : juce::String()) + ";" + (std::isfinite(o.pitchError) ? num(o.pitchError, 3) : juce::String())
                + ";" + (o.layerKnown ? num(o.layerStands, 3) : juce::String()) + ";" + csv(o.layerNote));
            for (const auto& rel : m.releases)
            {
                const bool moved = std::abs(rel.shift) > 1.0e-9;
                if (moved) ++result.releases;
                ++pipeReleases;
                ++writtenReleases[!moved ? 2 : ((o.layerShift != 0.0 || rel.how.isNotEmpty()) ? 1 : 0)];
                if (moved && rel.how.isNotEmpty() && m.action != 1)
                {
                    ownReleaseLow = std::min(ownReleaseLow, rel.shift); ownReleaseHigh = std::max(ownReleaseHigh, rel.shift);
                    ownReleaseAs = rel.how.fromFirstOccurrenceOf("as ", false, false).upToFirstOccurrenceOf(",", false, false).upToLastOccurrenceOf(".", false, false);
                }
                if (rel.how.isNotEmpty() && moved && std::abs(rel.shift - (std::isfinite(m.shift) ? m.shift : 0.0)) > 1.0e-6)
                {
                    ++result.releasesAligned;
                    releaseList.add(rel.file.getFullPathName() + ": " + (rel.shift >= 0.0 ? "+" : "") + num(rel.shift, 2) + " c - " + rel.how);
                }
                fileLines.add(csv(stopName) + ";" + csv(perspective) + ";" + csv(rel.file.getParentDirectory().getFullPathName()) + ";" + csv(rel.file.getFileName()) + ";release;" + juce::String(member.note)
                    + ";" + num(rel.chunkBefore, 5) + ";;;;;;;;" + o.method + ";;" + (moved ? "resampled" : "smpl chunk alone") + ";" + (moved ? num(rel.shift, 3) : juce::String())
                    + ";" + num(rel.chunkAfter, 5) + ";" + juce::String(rel.framesIn) + ";" + juce::String(rel.framesOut) + ";;;" + (m.repairedDb != 0.0 ? num(m.repairedDb, 2) : juce::String()) + ";" + csv(rel.how));
            }
            int loopIndex = 0;
            for (const auto& f : m.fits)
            {
                const juce::String how = f.lost ? "LOST" : (f.exact ? (f.measured == 0 ? "exact" : "exact (the file's own length)") : "rounded");
                loopLines.add(csv(r.folder.getFullPathName()) + ";" + csv(member.file.getFileName()) + ";attack;" + juce::String(++loopIndex) + ";" + juce::String(f.loop.start) + ";" + juce::String(f.loop.end)
                    + ";" + num(f.period, 3) + ";" + (f.lost ? juce::String() : juce::String(f.newStart)) + ";" + (f.lost ? juce::String() : juce::String(f.newStart + f.newLength))
                    + ";" + how + ";" + num(f.cents, 4) + ";" + num(f.seamBefore, 1) + ";" + num(f.seamBest, 1) + ";" + num(f.seamAfter, 1));
                ++result.loops;
                const auto whereLoop = path + " loop " + juce::String(loopIndex);
                if (f.lost) { ++result.loopsLost; ++loopsLostHere; lost.add(whereLoop); }
                else if (!f.exact) { ++result.loopsRounded; rounded.add(whereLoop); }
                if (!f.lost && !std::isnan(f.seamBefore) && !std::isnan(f.seamAfter) && f.seamAfter > f.seamBefore + 1.0)
                { ++result.loopsWorse; ++loopsWorseHere; worse.add(whereLoop + ": " + num(f.seamBefore, 1) + " -> " + num(f.seamAfter, 1) + " dB"); }
            }
        }
        // 0.9.201: the pipe's line of the readable report
        if (ownReleaseAs.isNotEmpty())
            did.add("releases " + (ownReleaseHigh - ownReleaseLow < 0.005 ? signedCents(ownReleaseLow) : num(ownReleaseLow, 2) + " .. " + signedCents(ownReleaseHigh)) + " (they go as " + ownReleaseAs + ")");
        if (loopsLostHere > 0) did.add(juce::String(loopsLostHere) + " LOOP(S) LOST");
        if (loopsWorseHere > 0) did.add(juce::String(loopsWorseHere) + " loop seam(s) more than 1 dB worse");
        if (!did.isEmpty())
        {
            juce::String files;
            if (pipeAttacks + pipeReleases > 0)
                files = "   [" + juce::String(pipeAttacks + pipeReleases) + " file" + (pipeAttacks + pipeReleases == 1 ? "" : "s") + (pipeReleases > 0 ? ", " + juce::String(pipeReleases) + " of them releases" : juce::String()) + "]";
            pipeLines[(size_t)u.stop].push_back({ pipeName, did.joinIntoString("; ") + files });
        }
    }

    auto medianOf = [](std::vector<double> v) { if (v.empty()) return nanValue(); std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
    juce::String text;
    text << "LibreOrgan Sampler " << ProjectInfo::versionString << " - the perspectives of every pipe brought to one pitch\n"
         << (options.write ? "WRITTEN: only the files listed as resampled or as given a smpl chunk were replaced; every other file is untouched."
                           : "DRY RUN: everything was measured and computed, NO file was touched.") << "\n"
         << "Organ: " << plan.organ << "\n"
         << "A file is moved when it stands " << num(limit, 2) << " cent or more from where most perspectives of its pipe stand.\n"
         << juce::Time::getCurrentTime().toString(true, true) << (result.cancelled ? "   CANCELLED before the end" : "") << "\n\n";
    text << "Stops with several perspectives: " << [&] { int n = 0; for (const auto& s : stops) if (s.ranks.size() >= 2) ++n; return n; }()
         << "; pipes compared: " << result.pipesCompared << " (" << result.filesMeasured << " files measured).\n"
         << "Files resampled to their pipe's other perspectives: " << result.attacks << " (with " << result.releases << " release file(s)); smpl chunk alone set: " << result.chunksOnly
         << "; files that stay as they are: " << result.unchanged << ".\n"
         << "Pipes whose smpl chunk was set by the sound (it stood " << num(chunkLimit, 2) << " c or more off, in its own terms): " << result.chunksBySound << ".\n"
         << (options.alignLayers ? "Velocity layers brought to their key's plain file by the lowest harmonic that sounds (from " + num(layerLimit, 2) + " c on): " + juce::String(result.layersAligned)
                                   + "; releases moved otherwise than the attack of their name: " + juce::String(result.releasesAligned) + ".\n"
                                 : juce::String("The velocity layers of a key keep their own tuning (--retune-perspectives-layers brings them and the releases to the key's plain file).\n"))
         << "Pipes left because their pitch could not be measured surely: " << result.uncertain << ". Failed: " << result.failed << ".\n"
         << "Loops carried over in the resampled files: " << result.loops << " - " << result.loopsRounded << " rounded plainly, " << result.loopsLost << " lost, "
         << result.loopsWorse << " with a seam more than 1 dB worse than before. Overs repaired: " << result.repaired << ".\n\n";
    for (size_t si = 0; si < stops.size(); ++si)
    {
        const auto& group = stops[si];
        const auto& sum = sums[si];
        if (group.ranks.size() < 2) continue;
        juce::StringArray perspectives;
        for (const int rankIndex : group.ranks) perspectives.add(plan.ranks[(size_t)rankIndex].perspective.isNotEmpty() ? plan.ranks[(size_t)rankIndex].perspective : juce::String("default"));
        text << group.name << " [" << perspectives.joinIntoString(", ") << "]: " << sum.pipes << " pipe(s), " << sum.files << " file(s)";
        if (sum.moved.empty() && sum.chunks == 0) text << " - every perspective at one pitch";
        for (const auto& [perspective, shifts] : sum.moved)
        {
            auto sorted = shifts;
            std::sort(sorted.begin(), sorted.end());
            text << "; " << perspective << ": " << (int)shifts.size() << " file(s) resampled, " << num(sorted.front(), 1) << " .. " << num(sorted.back(), 1) << " c (median " << num(medianOf(shifts), 1) << ")";
        }
        if (sum.chunks > 0) text << "; " << sum.chunks << " smpl chunk(s) alone";
        if (sum.noMajority > 0) text << "; " << sum.noMajority << " pipe(s) WITHOUT A MAJORITY";
        if (sum.uncertain > 0) text << "; " << sum.uncertain << " pipe(s) NOT MEASURED SURELY";
        text << "\n";
    }
    auto list = [&](const juce::String& title, const juce::StringArray& lines)
    {
        if (lines.isEmpty()) return;
        text << "\n" << title << " (" << lines.size() << "):\n";
        for (const auto& line : lines) text << "   " << line << "\n";
    };
    list("Pipes without a majority: no place holds more than half of the perspectives; the place taken as the reference is the first with the most files (a file the program believes by its own smpl chunk first) - LOOK AT THESE", noMajorityList);
    list("Pipes left as they are: their pitch could not be measured surely", uncertainList);
    list("Files that stand off by less than their measure can tell (a deep pipe measured by its lowest harmonics; unsteady harmonics alone): left as they are", doubtList);
    list("Pipes where the period of the whole sound and the harmonics cut out of it differ by more than 0.3 cent (the harmonics are taken)", differList);
    list("Velocity layers brought to their key's plain file", layerList);
    list("Releases moved otherwise than the attack of their name", releaseList);
    list("Pipes whose smpl chunk was set by the sound (the same chunk in every perspective)", soundChunkList);
    list("Files resampled (the shift; the measure taken; how many perspectives of the pipe agree)", movedList);
    list("Files whose smpl chunk alone was set to their pipe's (the sound agrees already)", chunkList);
    list("Loops rounded plainly", rounded);
    list("Loops lost", lost);
    list("Loops with a seam more than 1 dB worse than before", worse);
    list("Overs repaired (the take and its releases lowered together)", repaired);
    list("Notes", notes);

    // 0.9.201 retune.txt: what a person reads.
    juce::String human;
    {
        const int attacksWritten = writtenAttacks[0] + writtenAttacks[1] + writtenAttacks[2];
        const int releasesWritten = writtenReleases[0] + writtenReleases[1] + writtenReleases[2];
        auto row = [&](const juce::String& what, int attacks, int releases)
        {
            human << "   " << what.paddedRight(' ', 56) << juce::String(attacks).paddedLeft(' ', 6) << " attack files" << juce::String(releases).paddedLeft(' ', 7) << " release files\n";
        };
        human << "LibreOrgan Sampler " << ProjectInfo::versionString << " - the perspectives of every pipe brought to one pitch\n"
              << (options.write ? "WRITTEN: the files counted below were replaced, every other file is untouched."
                                : "DRY RUN: no file was touched. A run that writes would replace the files counted below.") << "\n"
              << "Organ: " << plan.organ << "\n"
              << juce::Time::getCurrentTime().toString(true, true) << (result.cancelled ? "   CANCELLED before the end" : "") << "\n"
              << "From where on something is done: a perspective is moved from " << num(limit, 2) << " c, a smpl chunk is set from " << num(chunkLimit, 2) << " c"
              << (options.alignLayers ? ", a velocity layer is brought to its plain file from " + num(layerLimit, 2) + " c" : juce::String(", velocity layers keep their own tuning")) << ".\n\n"
              << (options.write ? "Files written: " : "Files to write: ") << attacksWritten + releasesWritten << "\n";
        row("a perspective moved to the others of its pipe", writtenAttacks[0], writtenReleases[0]);
        if (options.alignLayers) row("a velocity layer (and its releases) to its plain file", writtenAttacks[1], writtenReleases[1]);
        row("the smpl chunk alone", writtenAttacks[2], writtenReleases[2]);
        human << "Attack files measured: " << result.filesMeasured << " in " << result.pipesCompared << " pipes; " << result.unchanged << " of them stay as they are.\n";
        if (result.uncertain > 0 || result.failed > 0 || result.loopsLost > 0)
            human << "LOOK: " << result.uncertain << " pipe(s) not measured surely, " << result.failed << " failed, " << result.loopsLost << " loop(s) lost.\n";
        juce::StringArray nothing;
        for (size_t si = 0; si < stops.size(); ++si)
        {
            if (stops[si].ranks.size() < 2) continue;
            const auto& lines = pipeLines[si];
            if (lines.empty()) { nothing.add(stops[si].name); continue; }
            int width = 0;
            for (const auto& line : lines) width = std::max(width, line.pipe.length());
            human << "\n" << stops[si].name << "\n";
            for (const auto& line : lines) human << "   " << line.pipe.paddedRight(' ', width + 3) << line.what << "\n";
        }
        if (!nothing.isEmpty()) human << "\nNothing to do in: " << nothing.joinIntoString(", ") << "\n";
        human << "\nEvery measured figure file by file: files.csv. The long lists and the notes: details.txt.\n";
    }
    result.text = human;
    if (options.reportFolder != juce::File())
    {
        options.reportFolder.createDirectory();
        options.reportFolder.getChildFile("retune.txt").replaceWithText(human, false, false, "\r\n");
        options.reportFolder.getChildFile("details.txt").replaceWithText(text, false, false, "\r\n");
        options.reportFolder.getChildFile("files.csv").replaceWithText(fileLines.joinIntoString("\r\n") + "\r\n");
        options.reportFolder.getChildFile("loops.csv").replaceWithText(loopLines.joinIntoString("\r\n") + "\r\n");
    }
    return result;
}
