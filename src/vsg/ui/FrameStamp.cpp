/* <editor-fold desc="MIT License">

Copyright(c) 2026 Robert Osfield

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

</editor-fold> */

#include <vsg/ui/FrameStamp.h>

using namespace vsg;

//////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// FrameStamp
//
FrameStamp::FrameStamp(const FrameStamp& rhs, const CopyOp& copyop) :
    Inherit(rhs, copyop),
    time(rhs.time),
    frameCount(rhs.frameCount),
    simulationTime(rhs.simulationTime)
{
}

void FrameStamp::read(Input& input)
{
    Object::read(input);

    uint64_t time_since_epoch;
    input.readValue<uint64_t>("time", time_since_epoch);
    time = clock::time_point(clock::time_point::duration(time_since_epoch));

    input.read("frameCount", frameCount);

    if (input.version_greater_equal(1, 1, 2))
    {
        input.read("simulationTime", simulationTime);
    }
}

void FrameStamp::write(Output& output) const
{
    Object::write(output);

    uint64_t time_since_epoch = time.time_since_epoch().count();
    output.writeValue<uint64_t>("time", time_since_epoch);

    output.write("frameCount", frameCount);

    if (output.version_greater_equal(1, 1, 2))
    {
        output.write("simulationTime", simulationTime);
    }
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// DataTime support
//
DateTime vsg::getCurrentDateTime()
{
    DateTime dateTime;

#if (__cpp_lib_chrono >= 201907L)
    const std::chrono::time_point now{std::chrono::system_clock::now()};

    const std::chrono::year_month_day ymd{std::chrono::floor<std::chrono::days>(now)};
    dateTime.year = static_cast<int>(ymd.year());
    dateTime.month = static_cast<unsigned>(ymd.month());
    dateTime.day = static_cast<unsigned>(ymd.day());

    std::chrono::hh_mm_ss hms{now - std::chrono::floor<std::chrono::days>(now)};
    dateTime.hour = hms.hours().count();
    dateTime.minute = hms.minutes().count();

    using double_seconds = std::chrono::duration<double>;
    dateTime.second = std::chrono::duration_cast<double_seconds>(hms.seconds() + hms.subseconds()).count();
#else
    std::time_t time_since_epoch = std::time(nullptr);
    std::tm* time_calander = gmtime(&time_since_epoch);

    dateTime.year = 1900 + time_calander->tm_year;
    dateTime.month = 1 + time_calander->tm_mon;
    dateTime.day = time_calander->tm_mday;
    dateTime.hour = time_calander->tm_hour;
    dateTime.minute = time_calander->tm_min;
    dateTime.second = static_cast<double>(time_calander->tm_sec);
#endif

    return dateTime;
}

void vsg::advanceDateTime(DateTime& dateTime, double seconds)
{
    // TODO: implement!
    dateTime.second += seconds;
    return;
}

double julianDay(const DateTime& dateTime)
{
    // TODO: implement!
    return static_cast<double>(dateTime.day);
}
