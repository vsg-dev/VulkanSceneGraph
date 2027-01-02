#pragma once

/* <editor-fold desc="MIT License">

Copyright(c) 2018 Robert Osfield

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

</editor-fold> */

#include <vsg/core/Inherit.h>

#include <chrono>

namespace vsg
{

    using clock = std::chrono::steady_clock;
    using time_point = clock::time_point;

    /// FrameStamp represents the time and frame count of a specific frame.
    class VSG_DECLSPEC FrameStamp : public Inherit<Object, FrameStamp>
    {
    public:
        FrameStamp() {}

        FrameStamp(const FrameStamp& rhs, const CopyOp& copyop = {});

        FrameStamp(time_point in_time, uint64_t in_frameCount, double in_simulationTime) :
            time(in_time),
            frameCount(in_frameCount),
            simulationTime(in_simulationTime) {}

        time_point time = {};
        uint64_t frameCount = 0;
        double simulationTime = 0.0;

        void read(Input& input) override;
        void write(Output& output) const override;
    };
    VSG_type_name(vsg::FrameStamp);

    /// Date and time struct
    struct DateTime
    {
        int zone = 0;        /// user defined zone code
        int year = 1970;     /// year, positive AD, negative BC
        int month = 1;       /// 1..12
        int day = 1;         /// 1..31
        int hour = 0;        /// 0..23
        int minute = 0;      /// 0..59
        float second = 0.0f; /// maybe positive or negative and greater than 60

        void read(vsg::Input& input)
        {
            input.read("zone", zone);
            input.read("year", year);
            input.read("month", month);
            input.read("day", day);
            input.read("hour", hour);
            input.read("minute", minute);
            input.read("second", second);
        }

        void write(vsg::Output& output) const
        {
            output.write("zone", zone);
            output.write("year", year);
            output.write("month", month);
            output.write("day", day);
            output.write("hour", hour);
            output.write("minute", minute);
            output.write("second", second);
        }
    };
    VSG_type_name(vsg::DateTime);

    template<>
    constexpr bool has_read_write<DateTime>() { return true; }

    /// Date and time encapsulated as a Value object.
    VSG_value(DateTimeValue, DateTime);

    /// get the current date and time in UTC.
    extern VSG_DECLSPEC DateTime getCurrentDateTime();

    /// add specified number of seconds to dateTime, updating its year, month, hour and minutes and seconds
    extern VSG_DECLSPEC void advanceDateTime(DateTime& dateTime, double seconds);

    /// compute the Julian Date (JD), is the Julian Day Number + fraction since noon, for specified by DataTime.
    extern VSG_DECLSPEC double julianDate(const DateTime& dateTime);

} // namespace vsg
