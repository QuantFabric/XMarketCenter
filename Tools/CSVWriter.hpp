#ifndef SHAREDMARKET_TOOLS_CSVEXPORT_HPP
#define SHAREDMARKET_TOOLS_CSVEXPORT_HPP

#include <cstddef>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <ostream>
#include <string>
#include <type_traits>
#include <vector>

namespace CSVWriter
{

inline bool WriteString(std::ostream& output, const char* value, std::size_t length)
{
    bool needsQuotes = false;
    for(std::size_t i = 0; i < length; ++i)
    {
        if(value[i] == ',' || value[i] == '"' || value[i] == '\n' || value[i] == '\r')
        {
            needsQuotes = true;
            break;
        }
    }

    if(!needsQuotes)
    {
        return static_cast<bool>(output.write(value, static_cast<std::streamsize>(length)));
    }

    if(!output.put('"'))
    {
        return false;
    }
    for(std::size_t i = 0; i < length; ++i)
    {
        if(value[i] == '"' && !output.put('"'))
        {
            return false;
        }
        if(!output.put(value[i]))
        {
            return false;
        }
    }
    return static_cast<bool>(output.put('"'));
}

template <std::size_t N>
bool WriteString(std::ostream& output, const char (&value)[N])
{
    return WriteString(output, value, strnlen(value, N));
}

inline bool WriteString(std::ostream& output, const std::string& value)
{
    return WriteString(output, value.data(), value.size());
}

inline bool WriteString(std::ostream& output, char value)
{
    if(value == '\0')
    {
        return true;
    }
    const char valueBuffer[2] = {value, '\0'};
    return WriteString(output, valueBuffer);
}

template <typename T>
std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<std::remove_cv_t<T>, char>, bool>
WriteValue(std::ostream& output, T value)
{
    if constexpr(std::is_signed_v<T>)
    {
        return static_cast<bool>(output << static_cast<long long>(value));
    }
    else
    {
        return static_cast<bool>(output << static_cast<unsigned long long>(value));
    }
}

template <typename T>
std::enable_if_t<std::is_floating_point_v<T>, bool>
WriteValue(std::ostream& output, T value)
{
    return static_cast<bool>(output << value);
}

inline bool WriteValue(std::ostream& output, char value)
{
    return WriteString(output, value);
}

inline bool WriteValue(std::ostream& output, const std::string& value)
{
    return WriteString(output, value);
}

class RecordWriter
{
public:
    explicit RecordWriter(std::ostream& output) noexcept
        : m_Output(output)
    {
    }

    template <typename Field>
    void Write(const Field& field)
    {
        if(!m_Result)
        {
            return;
        }
        if(!m_First && !(m_Output << ','))
        {
            m_Result = false;
            return;
        }
        m_First = false;
        if constexpr(std::is_array_v<std::remove_reference_t<decltype(field)>>)
        {
            m_Result = WriteString(m_Output, field);
        }
        else
        {
            m_Result = WriteValue(m_Output, field);
        }
    }

    bool Finish()
    {
        if(m_Result)
        {
            m_Result = static_cast<bool>(m_Output.put('\n'));
        }
        return m_Result;
    }

private:
    std::ostream& m_Output;
    bool m_First = true;
    bool m_Result = true;
};

template <typename... Fields>
bool WriteRecord(std::ostream& output, const Fields&... fields)
{
    RecordWriter writer(output);
    (writer.Write(fields), ...);
    return writer.Finish();
}

template <typename Item, typename WriteHeader, typename WriteItem>
bool Export(const std::string& csvPath,
            const std::vector<Item>& items,
            WriteHeader&& writeHeader,
            WriteItem&& writeItem)
{
    std::ofstream output(csvPath, std::ios::out | std::ios::trunc);
    if(!output.is_open())
    {
        return false;
    }

    output.imbue(std::locale::classic());
    output << std::setprecision(std::numeric_limits<double>::max_digits10);
    if(!writeHeader(output))
    {
        return false;
    }
    for(const Item& item : items)
    {
        if(!writeItem(output, item))
        {
            return false;
        }
    }

    output.flush();
    if(!output.good())
    {
        return false;
    }
    output.close();
    return !output.fail();
}

} // namespace CSVWriter

#endif
