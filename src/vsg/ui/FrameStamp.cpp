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

    using type_seconds = std::chrono::duration<decltype(dateTime.second)>;
    dateTime.second = std::chrono::duration_cast<type_seconds>(hms.seconds() + hms.subseconds()).count();
#else
    std::time_t time_since_epoch = std::time(nullptr);
    std::tm* time_calander = gmtime(&time_since_epoch);

    dateTime.year = 1900 + time_calander->tm_year;
    dateTime.month = 1 + time_calander->tm_mon;
    dateTime.day = time_calander->tm_mday;
    dateTime.hour = time_calander->tm_hour;
    dateTime.minute = time_calander->tm_min;
    dateTime.second = static_cast<decltype(dateTime.second)>(time_calander->tm_sec);
#endif

    return dateTime;
}

// following implementations:
// Copyright (c) 2026 Hammes Software Engineering (Pty) Ltd
// MIT licence, see LICENSE-MIT.
namespace
{
    constexpr double kDeg2Rad = 0.017453292519943295;
    constexpr double kRad2Deg = 57.29577951308232;

    inline double dsin(double _deg) { return std::sin(_deg * kDeg2Rad); }
    inline double dcos(double _deg) { return std::cos(_deg * kDeg2Rad); }
    inline double dtan(double _deg) { return std::tan(_deg * kDeg2Rad); }

    inline double wrap360(double _deg)
    {
        double d = std::fmod(_deg, 360.0);
        return (d < 0.0) ? d + 360.0 : d;
    }

    inline bool isLeapYear(int _y)
    {
        return (_y % 4 == 0 && _y % 100 != 0) || (_y % 400 == 0);
    }

    int daysInMonth(int _year, int _month)
    {
        static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        return days[_month - 1] + ((_month == 2 && isLeapYear(_year)) ? 1 : 0);
    }

    //  solarClock::setDate's clamp. EarthworksFX goes through day-of-year and back, which lands
    //  on the same month / day.
    void clampDate(const DateTime& _c, int& _outMonth, int& _outDay)
    {
        _outMonth = std::max(1, std::min(12, static_cast<int>(_c.month)));
        _outDay = std::max(1, std::min(daysInMonth(static_cast<int>(_c.year), static_cast<int>(_outMonth)), static_cast<int>(_c.day)));
    }

    double utcHours(const DateTime& dt) { return static_cast<double>(dt.hour) + static_cast<double>(dt.minute) / 60.0 + static_cast<double>(dt.second) / 3600.0; }

} // namespace

double vsg::julianDate(const DateTime& _c)
{
    int month = 0, day = 0;
    clampDate(_c, month, day);

    int Y = _c.year;
    int M = month;
    if (M <= 2)
    {
        Y -= 1;
        M += 12;
    }

    const int A = Y / 100;
    const int B = 2 - A + (A / 4);

    const double jd0 = std::floor(365.25 * (Y + 4716)) + std::floor(30.6001 * (M + 1)) + day + B - 1524.5;

    return jd0 + utcHours(_c) / 24.0;
}

//  EarthworksFX solarClock::advance, which counts days of the year: the month / day go through that
//  count and back, so both projects carry dates the same way.
void vsg::advanceDateTime(DateTime& dt, double _seconds)
{
    static const int cumulative[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    const auto daysInYear = [](int _y) { return isLeapYear(_y) ? 366 : 365; };

    // whole days apart from the time of day, so a step of years keeps the clock time exact
    double t = utcHours(dt) * 3600.0 + _seconds;
    double days = std::floor(t / 86400.0);
    t -= days * 86400.0;
    if (t >= 86400.0)
    {
        t -= 86400.0;
        days += 1.0;
    } // floor rounding can leave a full day
    if (t < 0.0) t = 0.0;

    dt.hour = (int)(t / 3600.0);
    t -= dt.hour * 3600.0;
    dt.minute = (int)(t / 60.0);
    dt.second = static_cast<decltype(dt.second)>(t - dt.minute * 60.0);

    int m = 0, dd = 0;
    clampDate(dt, m, dd);
    int d = cumulative[m - 1] + dd + ((m > 2 && isLeapYear(dt.year)) ? 1 : 0) + (int)days;
    while (d < 1)
    {
        dt.year--;
        d += daysInYear(dt.year);
    }
    while (d > daysInYear(dt.year))
    {
        d -= daysInYear(dt.year);
        dt.year++;
    }

    const int leap = isLeapYear(dt.year) ? 1 : 0;
    dt.month = 1;
    dt.day = d;
    for (int i = 12; i >= 1; i--)
    {
        const int start = cumulative[i - 1] + (i > 2 ? leap : 0);
        if (d > start)
        {
            dt.month = i;
            dt.day = d - start;
            break;
        }
    }
}
