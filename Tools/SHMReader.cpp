
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <fmt/format.h>
#include "PackMessage.hpp"
#include "SPMCQueue.hpp"
#include "CSVWriter.hpp"

namespace SHMReader
{

using CSVWriter::RecordWriter;

void WriteSSEHeaderColumns(RecordWriter& row)
{
    row.Write("SeqNum");
    row.Write("MsgType");
    row.Write("MsgLen");
    row.Write("ExchangeID");
    row.Write("Year");
    row.Write("Month");
    row.Write("Day");
    row.Write("SendTime");
    row.Write("CategoryID");
    row.Write("MsgSeqID");
    row.Write("SeqLostFlag");
}

void WriteSSEHeaderValues(RecordWriter& row, const Message::TSSEHeader& header)
{
    row.Write(header.SeqNum);
    row.Write(header.MsgType);
    row.Write(header.MsgLen);
    row.Write(header.ExchangeID);
    row.Write(header.Year);
    row.Write(header.Month);
    row.Write(header.Day);
    row.Write(header.SendTime);
    row.Write(header.CategoryID);
    row.Write(header.MsgSeqID);
    row.Write(header.SeqLostFlag);
}

void WriteSZEHeaderColumns(RecordWriter& row)
{
    row.Write("SeqNum");
    row.Write("MsgType");
    row.Write("SecuType");
    row.Write("SubSecuType");
    row.Write("Symbol");
    row.Write("ExchangeID");
    row.Write("QuoteUpdateTime");
    row.Write("ChannelNo");
    row.Write("SequenceNum");
    row.Write("MDStreamID");
}

void WriteSZEHeaderValues(RecordWriter& row, const Message::TSZEHeader& header)
{
    row.Write(header.SeqNum);
    row.Write(header.MsgType);
    row.Write(header.SecuType);
    row.Write(header.SubSecuType);
    row.Write(header.Symbol);
    row.Write(header.ExchangeID);
    row.Write(header.QuoteUpdateTime);
    row.Write(header.ChannelNo);
    row.Write(header.SequenceNum);
    row.Write(header.MDStreamID);
}

void WriteDepthColumns(RecordWriter& row)
{
    for(int level = 1; level <= 10; ++level)
    {
        row.Write(std::string("BidPrice") + std::to_string(level));
        row.Write(std::string("BidVolume") + std::to_string(level));
    }
    for(int level = 1; level <= 10; ++level)
    {
        row.Write(std::string("AskPrice") + std::to_string(level));
        row.Write(std::string("AskVolume") + std::to_string(level));
    }
}

template <std::size_t N>
void WriteDepthValues(RecordWriter& row, const Message::PriceLevel (&levels)[N])
{
    for(const Message::PriceLevel& level : levels)
    {
        row.Write(level.Price);
        row.Write(level.Volume);
    }
}

bool WriteFutureHeader(std::ostream& output)
{
    RecordWriter row(output);
    row.Write("ExchangeID");
    row.Write("Ticker");
    row.Write("TradingDay");
    row.Write("ActionDay");
    row.Write("UpdateTime");
    row.Write("MillSec");
    row.Write("Volume");
    row.Write("LastPrice");
    row.Write("Turnover");
    row.Write("PreSettlementPrice");
    row.Write("SettlementPrice");
    row.Write("PreClosePrice");
    row.Write("OpenInterest");
    row.Write("OpenPrice");
    row.Write("ClosePrice");
    row.Write("HighPrice");
    row.Write("LowPrice");
    row.Write("UpperLimitPrice");
    row.Write("LowerLimitPrice");
    for(int level = 1; level <= 5; ++level)
    {
        row.Write(std::string("BidPrice") + std::to_string(level));
        row.Write(std::string("BidVolume") + std::to_string(level));
        row.Write(std::string("AskPrice") + std::to_string(level));
        row.Write(std::string("AskVolume") + std::to_string(level));
    }
    row.Write("CurrDelta");
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteFuture(std::ostream& output, const Message::TFutureMarketData& item)
{
    RecordWriter row(output);
    row.Write(item.ExchangeID);
    row.Write(item.Ticker);
    row.Write(item.TradingDay);
    row.Write(item.ActionDay);
    row.Write(item.UpdateTime);
    row.Write(item.MillSec);
    row.Write(item.Volume);
    row.Write(item.LastPrice);
    row.Write(item.Turnover);
    row.Write(item.PreSettlementPrice);
    row.Write(item.SettlementPrice);
    row.Write(item.PreClosePrice);
    row.Write(item.OpenInterest);
    row.Write(item.OpenPrice);
    row.Write(item.ClosePrice);
    row.Write(item.HighPrice);
    row.Write(item.LowPrice);
    row.Write(item.UpperLimitPrice);
    row.Write(item.LowerLimitPrice);
    row.Write(item.BidPrice1);
    row.Write(item.BidVolume1);
    row.Write(item.AskPrice1);
    row.Write(item.AskVolume1);
    row.Write(item.BidPrice2);
    row.Write(item.BidVolume2);
    row.Write(item.AskPrice2);
    row.Write(item.AskVolume2);
    row.Write(item.BidPrice3);
    row.Write(item.BidVolume3);
    row.Write(item.AskPrice3);
    row.Write(item.AskVolume3);
    row.Write(item.BidPrice4);
    row.Write(item.BidVolume4);
    row.Write(item.AskPrice4);
    row.Write(item.AskVolume4);
    row.Write(item.BidPrice5);
    row.Write(item.BidVolume5);
    row.Write(item.AskPrice5);
    row.Write(item.AskVolume5);
    row.Write(item.CurrDelta);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteCFFEXSnapshotHeader(std::ostream& output)
{
    RecordWriter row(output);
    row.Write("Ticker");
    row.Write("TradingDay");
    row.Write("UpdateTime");
    row.Write("MillSec");
    row.Write("LastPrice");
    row.Write("Volume");
    row.Write("Turnover");
    row.Write("OpenPrice");
    row.Write("ClosePrice");
    row.Write("SettlementPrice");
    row.Write("OpenInterest");
    row.Write("CurrDelta");
    row.Write("HighPrice");
    row.Write("LowPrice");
    row.Write("UpperLimitPrice");
    row.Write("LowerLimitPrice");
    for(int level = 1; level <= 5; ++level)
    {
        row.Write(std::string("BidPrice") + std::to_string(level));
        row.Write(std::string("BidVolume") + std::to_string(level));
        row.Write(std::string("AskPrice") + std::to_string(level));
        row.Write(std::string("AskVolume") + std::to_string(level));
    }
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteCFFEXSnapshot(std::ostream& output, const Message::TCFFEXSnapShot& item)
{
    RecordWriter row(output);
    row.Write(item.Ticker);
    row.Write(item.TradingDay);
    row.Write(item.UpdateTime);
    row.Write(item.MillSec);
    row.Write(item.LastPrice);
    row.Write(item.Volume);
    row.Write(item.Turnover);
    row.Write(item.OpenPrice);
    row.Write(item.ClosePrice);
    row.Write(item.SettlementPrice);
    row.Write(item.OpenInterest);
    row.Write(item.CurrDelta);
    row.Write(item.HighPrice);
    row.Write(item.LowPrice);
    row.Write(item.UpperLimitPrice);
    row.Write(item.LowerLimitPrice);
    row.Write(item.BidPrice1);
    row.Write(item.BidVolume1);
    row.Write(item.AskPrice1);
    row.Write(item.AskVolume1);
    row.Write(item.BidPrice2);
    row.Write(item.BidVolume2);
    row.Write(item.AskPrice2);
    row.Write(item.AskVolume2);
    row.Write(item.BidPrice3);
    row.Write(item.BidVolume3);
    row.Write(item.AskPrice3);
    row.Write(item.AskVolume3);
    row.Write(item.BidPrice4);
    row.Write(item.BidVolume4);
    row.Write(item.AskPrice4);
    row.Write(item.AskVolume4);
    row.Write(item.BidPrice5);
    row.Write(item.BidVolume5);
    row.Write(item.AskPrice5);
    row.Write(item.AskVolume5);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSHFESnapshotHeader(std::ostream& output)
{
    RecordWriter row(output);
    row.Write("Ticker");
    row.Write("UpdateTime");
    row.Write("MillSec");
    row.Write("LastPrice");
    row.Write("Volume");
    row.Write("Turnover");
    row.Write("OpenInterest");
    row.Write("HighPrice");
    row.Write("LowPrice");
    row.Write("UpperLimitPrice");
    row.Write("LowerLimitPrice");
    row.Write("TotalBidVolume");
    row.Write("TotalBidValue");
    row.Write("TotalAskVolume");
    row.Write("TotalAskValue");
    for(int level = 1; level <= 5; ++level)
    {
        row.Write(std::string("BidPrice") + std::to_string(level));
        row.Write(std::string("BidVolume") + std::to_string(level));
        row.Write(std::string("AskPrice") + std::to_string(level));
        row.Write(std::string("AskVolume") + std::to_string(level));
    }
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSHFESnapshot(std::ostream& output, const Message::TSHFESnapShot& item)
{
    RecordWriter row(output);
    row.Write(item.Ticker);
    row.Write(item.UpdateTime);
    row.Write(item.MillSec);
    row.Write(item.LastPrice);
    row.Write(item.Volume);
    row.Write(item.Turnover);
    row.Write(item.OpenInterest);
    row.Write(item.HighPrice);
    row.Write(item.LowPrice);
    row.Write(item.UpperLimitPrice);
    row.Write(item.LowerLimitPrice);
    row.Write(item.TotalBidVolume);
    row.Write(item.TotalBidValue);
    row.Write(item.TotalAskVolume);
    row.Write(item.TotalAskValue);
    row.Write(item.BidPrice1);
    row.Write(item.BidVolume1);
    row.Write(item.AskPrice1);
    row.Write(item.AskVolume1);
    row.Write(item.BidPrice2);
    row.Write(item.BidVolume2);
    row.Write(item.AskPrice2);
    row.Write(item.AskVolume2);
    row.Write(item.BidPrice3);
    row.Write(item.BidVolume3);
    row.Write(item.AskPrice3);
    row.Write(item.AskVolume3);
    row.Write(item.BidPrice4);
    row.Write(item.BidVolume4);
    row.Write(item.AskPrice4);
    row.Write(item.AskVolume4);
    row.Write(item.BidPrice5);
    row.Write(item.BidVolume5);
    row.Write(item.AskPrice5);
    row.Write(item.AskVolume5);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSSEIndexHeader(std::ostream& output)
{
    RecordWriter row(output);
    WriteSSEHeaderColumns(row);
    row.Write("QuoteUpdateTime");
    row.Write("Symbol");
    row.Write("SecuType");
    row.Write("PrevClose");
    row.Write("OpenPrice");
    row.Write("TotalValue");
    row.Write("HighPrice");
    row.Write("LowPrice");
    row.Write("LastPrice");
    row.Write("TotalVolume");
    row.Write("ClosePrice");
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSSEIndex(std::ostream& output, const Message::TSSEIndex& item)
{
    RecordWriter row(output);
    WriteSSEHeaderValues(row, item.Header);
    row.Write(item.QuoteUpdateTime);
    row.Write(item.Symbol);
    row.Write(item.SecuType);
    row.Write(item.PrevClose);
    row.Write(item.OpenPrice);
    row.Write(item.TotalValue);
    row.Write(item.HighPrice);
    row.Write(item.LowPrice);
    row.Write(item.LastPrice);
    row.Write(item.TotalVolume);
    row.Write(item.ClosePrice);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSSESnapshotHeader(std::ostream& output)
{
    RecordWriter row(output);
    WriteSSEHeaderColumns(row);
    row.Write("QuoteUpdateTime");
    row.Write("Symbol");
    row.Write("SecuType");
    row.Write("DataType");
    row.Write("PrevClose");
    row.Write("OpenPrice");
    row.Write("HighPrice");
    row.Write("LowPrice");
    row.Write("LastPrice");
    row.Write("ClosePrice");
    row.Write("InstrumentStatus");
    row.Write("TradingStatus");
    row.Write("TradesNumber");
    row.Write("TotalVolume");
    row.Write("TotalValue");
    row.Write("TotalBidQty");
    row.Write("WeightedAvgBidPx");
    row.Write("TotalAskQty");
    row.Write("WeightedAvgAskPx");
    row.Write("YieldToMaturity");
    row.Write("BidDepth");
    row.Write("AskDepth");
    WriteDepthColumns(row);
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSSESnapshot(std::ostream& output, const Message::TSSESnapShot& item)
{
    RecordWriter row(output);
    WriteSSEHeaderValues(row, item.Header);
    row.Write(item.QuoteUpdateTime);
    row.Write(item.Symbol);
    row.Write(item.SecuType);
    row.Write(item.DataType);
    row.Write(item.PrevClose);
    row.Write(item.OpenPrice);
    row.Write(item.HighPrice);
    row.Write(item.LowPrice);
    row.Write(item.LastPrice);
    row.Write(item.ClosePrice);
    row.Write(item.InstrumentStatus);
    row.Write(item.TradingStatus);
    row.Write(item.TradesNumber);
    row.Write(item.TotalVolume);
    row.Write(item.TotalValue);
    row.Write(item.TotalBidQty);
    row.Write(item.WeightedAvgBidPx);
    row.Write(item.TotalAskQty);
    row.Write(item.WeightedAvgAskPx);
    row.Write(item.YieldToMaturity);
    row.Write(item.BidDepth);
    row.Write(item.AskDepth);
    WriteDepthValues(row, item.Bids);
    WriteDepthValues(row, item.Asks);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSSETickOrderHeader(std::ostream& output)
{
    RecordWriter row(output);
    WriteSSEHeaderColumns(row);
    row.Write("OrderIndex");
    row.Write("ChannelID");
    row.Write("Symbol");
    row.Write("OrderTime");
    row.Write("OrderType");
    row.Write("OrderNo");
    row.Write("OrderPrice");
    row.Write("Balance");
    row.Write("OrderBSFlag");
    row.Write("BizIndex");
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSSETickOrder(std::ostream& output, const Message::TSSETickOrder& item)
{
    RecordWriter row(output);
    WriteSSEHeaderValues(row, item.Header);
    row.Write(item.OrderIndex);
    row.Write(item.ChannelID);
    row.Write(item.Symbol);
    row.Write(item.OrderTime);
    row.Write(item.OrderType);
    row.Write(item.OrderNo);
    row.Write(item.OrderPrice);
    row.Write(item.Balance);
    row.Write(item.OrderBSFlag);
    row.Write(item.BizIndex);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSSETickTradeHeader(std::ostream& output)
{
    RecordWriter row(output);
    WriteSSEHeaderColumns(row);
    row.Write("TradeIndex");
    row.Write("ChannelID");
    row.Write("Symbol");
    row.Write("TradeTime");
    row.Write("TradePrice");
    row.Write("TradeVolume");
    row.Write("TradeValue");
    row.Write("TradeBuyNo");
    row.Write("TradeSellNo");
    row.Write("TradeBSFlag");
    row.Write("BizIndex");
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSSETickTrade(std::ostream& output, const Message::TSSETickTrade& item)
{
    RecordWriter row(output);
    WriteSSEHeaderValues(row, item.Header);
    row.Write(item.TradeIndex);
    row.Write(item.ChannelID);
    row.Write(item.Symbol);
    row.Write(item.TradeTime);
    row.Write(item.TradePrice);
    row.Write(item.TradeVolume);
    row.Write(item.TradeValue);
    row.Write(item.TradeBuyNo);
    row.Write(item.TradeSellNo);
    row.Write(item.TradeBSFlag);
    row.Write(item.BizIndex);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSZEIndexHeader(std::ostream& output)
{
    RecordWriter row(output);
    WriteSZEHeaderColumns(row);
    row.Write("TradesNumber");
    row.Write("TotalVolume");
    row.Write("TotolValue");
    row.Write("LastPrice");
    row.Write("PrevClose");
    row.Write("OpenPrice");
    row.Write("HighPrice");
    row.Write("LowPrice");
    row.Write("ClosePrice");
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSZEIndex(std::ostream& output, const Message::TSZEIndex& item)
{
    RecordWriter row(output);
    WriteSZEHeaderValues(row, item.Header);
    row.Write(item.TradesNumber);
    row.Write(item.TotalVolume);
    row.Write(item.TotolValue);
    row.Write(item.LastPrice);
    row.Write(item.PrevClose);
    row.Write(item.OpenPrice);
    row.Write(item.HighPrice);
    row.Write(item.LowPrice);
    row.Write(item.ClosePrice);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSZESnapshotHeader(std::ostream& output)
{
    RecordWriter row(output);
    WriteSZEHeaderColumns(row);
    row.Write("TradingPhaseCode");
    row.Write("TradesNumber");
    row.Write("TotalVolume");
    row.Write("TotalValue");
    row.Write("PrevClose");
    row.Write("LastPrice");
    row.Write("OpenPrice");
    row.Write("HighPrice");
    row.Write("LowPrice");
    row.Write("ClosePrice");
    row.Write("TotalBidWVP");
    row.Write("TotalBidQty");
    row.Write("TotalAskWVP");
    row.Write("TotalAskQty");
    row.Write("LPV");
    row.Write("IOPV");
    row.Write("UpperLimitPrice");
    row.Write("LowerLimitPrice");
    row.Write("OpenInterest");
    WriteDepthColumns(row);
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSZESnapshot(std::ostream& output, const Message::TSZESnapShot& item)
{
    RecordWriter row(output);
    WriteSZEHeaderValues(row, item.Header);
    row.Write(item.TradingPhaseCode);
    row.Write(item.TradesNumber);
    row.Write(item.TotalVolume);
    row.Write(item.TotalValue);
    row.Write(item.PrevClose);
    row.Write(item.LastPrice);
    row.Write(item.OpenPrice);
    row.Write(item.HighPrice);
    row.Write(item.LowPrice);
    row.Write(item.ClosePrice);
    row.Write(item.TotalBidWVP);
    row.Write(item.TotalBidQty);
    row.Write(item.TotalAskWVP);
    row.Write(item.TotalAskQty);
    row.Write(item.LPV);
    row.Write(item.IOPV);
    row.Write(item.UpperLimitPrice);
    row.Write(item.LowerLimitPrice);
    row.Write(item.OpenInterest);
    WriteDepthValues(row, item.Bids);
    WriteDepthValues(row, item.Asks);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSZETickOrderHeader(std::ostream& output)
{
    RecordWriter row(output);
    WriteSZEHeaderColumns(row);
    row.Write("Price");
    row.Write("Volume");
    row.Write("Side");
    row.Write("OrderType");
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSZETickOrder(std::ostream& output, const Message::TSZETickOrder& item)
{
    RecordWriter row(output);
    WriteSZEHeaderValues(row, item.Header);
    row.Write(item.Price);
    row.Write(item.Volume);
    row.Write(item.Side);
    row.Write(item.OrderType);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

bool WriteSZETickTradeHeader(std::ostream& output)
{
    RecordWriter row(output);
    WriteSZEHeaderColumns(row);
    row.Write("TradeBuyNo");
    row.Write("TradeSellNo");
    row.Write("TradePrice");
    row.Write("TradeVolume");
    row.Write("ExecType");
    row.Write("RecvMarketTime");
    return row.Finish();
}

bool WriteSZETickTrade(std::ostream& output, const Message::TSZETickTrade& item)
{
    RecordWriter row(output);
    WriteSZEHeaderValues(row, item.Header);
    row.Write(item.TradeBuyNo);
    row.Write(item.TradeSellNo);
    row.Write(item.TradePrice);
    row.Write(item.TradeVolume);
    row.Write(item.ExecType);
    row.Write(item.RecvMarketTime);
    return row.Finish();
}

template <typename Item>
bool ReadHistory(const PerfUtil::SPMCQueue<Item>& queue, std::vector<Item>& items, std::string& error)
{
    const uint64_t endSequence = queue.WriteIndex();
    const uint64_t capacity = queue.Capacity();
    const uint64_t startSequence = endSequence > capacity ? endSequence - capacity : 0;
    auto reader = queue.GetReader(startSequence);

    items.reserve(static_cast<std::size_t>(endSequence - startSequence));
    while(reader.NextSequence() < endSequence)
    {
        Item item = {};
        uint64_t sequence = 0;
        const uint64_t expectedSequence = reader.NextSequence();
        if(!reader.ReadNext(item, &sequence))
        {
            error = "sequence " + std::to_string(expectedSequence) +
                    " was overwritten or failed validation before snapshot end " +
                    std::to_string(endSequence);
            return false;
        }
        items.push_back(item);
    }
    return true;
}

template <typename Item, typename WriteHeader, typename WriteItem>
int ExportQueue(const std::string& queuePath, const std::string& csvPath, WriteHeader&& writeHeader, WriteItem&& writeItem)
{
    struct stat queueStatus = {};
    if(stat(queuePath.c_str(), &queueStatus) != 0 || !S_ISREG(queueStatus.st_mode))
    {
        std::fprintf(stderr, "Invalid shared memory queue file: %s\n", queuePath.c_str());
        return 1;
    }

    auto queue = PerfUtil::SHMSPMCQueue<Item>::Open(queuePath.c_str());
    if(!queue.Valid())
    {
        std::fprintf(stderr, "Opening shared memory queue %s failed\n", queuePath.c_str());
        return 1;
    }

    std::vector<Item> items;
    std::string readError;
    if(!ReadHistory(queue.Get(), items, readError))
    {
        std::fprintf(stderr, "Reading shared memory queue %s failed: %s\n",
                     queuePath.c_str(),
                     readError.c_str());
        return 1;
    }

    if(!CSVWriter::Export(csvPath, items, writeHeader, writeItem))
    {
        std::fprintf(stderr, "Writing CSV file %s failed\n", csvPath.c_str());
        return 1;
    }
    return 0;
}

} // namespace SHMReader

void printHelp(FILE* output = stdout)
{
    std::fprintf(output,
                 "Usage:  SHMReader -t <Msg Type> -s <SHM File Path> -o <CSV File Path>\n"
                 "\t-t: Msg Type, 20:TFutureMarketData, 21:TCFFEXSnapShot, 22:TSHFESnapShot, "
                 "31:TSSEIndex, 32:TSSETickOrder, 33:TSSETickTrade, 34:TSSESnapShot, "
                 "41:TSZEIndex, 42:TSZETickOrder, 43:TSZETickTrade, 44:TSZESnapShot\n"
                 "\t-s: SHM File Path\n"
                 "\t-o: CSV File Path\n");
}

bool ParseMessageType(const std::string& value, int& messageType)
{
    if(value.empty())
    {
        return false;
    }

    const char* begin = value.data();
    const char* end = begin + value.size();
    const std::from_chars_result result = std::from_chars(begin, end, messageType);
    return result.ec == std::errc() &&
           result.ptr == end;
}

int main(int argc, char* argv[])
{
    std::string messageTypeValue;
    std::string shmPath;
    std::string csvPath;
    int ch = 0;
    while((ch = getopt(argc, argv, "t:s:o:h")) != -1)
    {
        switch(ch)
        {
        case 't':
            messageTypeValue = optarg;
            break;
        case 's':
            shmPath = optarg;
            break;
        case 'o':
            csvPath = optarg;
            break;
        case 'h':
            printHelp();
            return 0;
        case '?':
        default:
            printHelp(stderr);
            return 1;
        }
    }

    int messageType = -1;
    if(!ParseMessageType(messageTypeValue, messageType) ||
       shmPath.empty() ||
       csvPath.empty())
    {
        printHelp(stderr);
        return 1;
    }

    switch(messageType)
    {
    case 20:
        return SHMReader::ExportQueue<Message::TFutureMarketData>(
            shmPath, csvPath, SHMReader::WriteFutureHeader, SHMReader::WriteFuture);
    case 21:
        return SHMReader::ExportQueue<Message::TCFFEXSnapShot>(
            shmPath, csvPath, SHMReader::WriteCFFEXSnapshotHeader, SHMReader::WriteCFFEXSnapshot);
    case 22:
        return SHMReader::ExportQueue<Message::TSHFESnapShot>(
            shmPath, csvPath, SHMReader::WriteSHFESnapshotHeader, SHMReader::WriteSHFESnapshot);
    case 31:
        return SHMReader::ExportQueue<Message::TSSEIndex>(
            shmPath, csvPath, SHMReader::WriteSSEIndexHeader, SHMReader::WriteSSEIndex);
    case 34:
        return SHMReader::ExportQueue<Message::TSSESnapShot>(
            shmPath, csvPath, SHMReader::WriteSSESnapshotHeader, SHMReader::WriteSSESnapshot);
    case 32:
        return SHMReader::ExportQueue<Message::TSSETickOrder>(
            shmPath, csvPath, SHMReader::WriteSSETickOrderHeader, SHMReader::WriteSSETickOrder);
    case 33:
        return SHMReader::ExportQueue<Message::TSSETickTrade>(
            shmPath, csvPath, SHMReader::WriteSSETickTradeHeader, SHMReader::WriteSSETickTrade);
    case 41:
        return SHMReader::ExportQueue<Message::TSZEIndex>(
            shmPath, csvPath, SHMReader::WriteSZEIndexHeader, SHMReader::WriteSZEIndex);
    case 42:
        return SHMReader::ExportQueue<Message::TSZETickOrder>(
            shmPath, csvPath, SHMReader::WriteSZETickOrderHeader, SHMReader::WriteSZETickOrder);
    case 43:
        return SHMReader::ExportQueue<Message::TSZETickTrade>(
            shmPath, csvPath, SHMReader::WriteSZETickTradeHeader, SHMReader::WriteSZETickTrade);
    case 44:
        return SHMReader::ExportQueue<Message::TSZESnapShot>(
            shmPath, csvPath, SHMReader::WriteSZESnapshotHeader, SHMReader::WriteSZESnapshot);
    default:
        printHelp(stderr);
        return 1;
    }
}
// g++ -std=c++17 -fPIC -O3 SHMReader.cpp CSVWriter.hpp -o SHMReader -I/home/yangyl/XOS/QuantFabric/XAPI/FMTLogger/include
