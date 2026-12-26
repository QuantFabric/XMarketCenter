#ifndef CTPMARKETDATALOGGER_HPP
#define CTPMARKETDATALOGGER_HPP

#include <memory>
#include <string>

#include "MarketData.hpp"
#include "Singleton.hpp"

class DataLogger
{
    friend Utils::Singleton<DataLogger>;

public:
    ~DataLogger();

    void WriteFutureMarketData(const MarketData::TFutureMarketData& data);

private:
    DataLogger();
    DataLogger(const DataLogger&) = delete;
    DataLogger& operator=(const DataLogger&) = delete;

    struct Impl;
    std::unique_ptr<Impl> m_Impl;
};

#endif // CTPMARKETDATALOGGER_HPP
