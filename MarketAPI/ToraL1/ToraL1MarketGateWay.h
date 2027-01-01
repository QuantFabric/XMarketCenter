#ifndef TORAL1MARKETGATEWAY_H
#define TORAL1MARKETGATEWAY_H

#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <string.h>
#include <stdio.h>
#include "ConfigUtil.hpp"
#include "FMTLogger.hpp"
#include "MarketGateWay.hpp"
#include "TORATstpXMdApi.h"


class ToraL1MarketGateWay : public MarketGateWay, public TORALEV1API::CTORATstpXMdSpi
{
public:
    explicit ToraL1MarketGateWay();
    virtual ~ToraL1MarketGateWay();
public:
    virtual bool LoadAPIConfig();
    virtual void Run();
    virtual void GetCommitID(std::string& CommitID, std::string& UtilsCommitID);
    virtual void GetAPIVersion(std::string& APIVersion);
protected:
    void CreateSHMQueue();
    void SubscribeMarketData(uint32_t mode = 1);
    void SubscribeRapidMarketData(uint32_t mode = 1);
protected:
    TORALEV1API::CTORATstpXMdApi* m_pMdAPI;
    ConfigUtil::ToraMarketConfig m_ToraMarketConfig;
    PerfUtil::SHMSPMCQueue<Message::TSSESnapShot> m_SSESnapShotQueue;
    PerfUtil::SHMSPMCQueue<Message::TSZESnapShot> m_SZESnapShotQueue;
public:
    ///当客户端与交易后台建立起通信连接时（还未登录前），该方法被调用。
    virtual void OnFrontConnected();
    ///当客户端与交易后台通信连接断开时，该方法被调用。当发生这个情况后，API会自动重新连接，客户端可不做处理。
    ///        -3 连接已断开
    ///        -4 网络读失败
    ///        -5 网络写失败
    ///        -6 订阅流错误
    ///        -7 流序号错误
    ///        -8 错误的心跳报文
    ///        -9 错误的报文
    virtual void OnFrontDisconnected(int nReason);
    ///获取连接信息应答
    virtual void OnRspGetConnectionInfo(TORALEV1API::CTORATstpConnectionInfoField *pConnectionInfoField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID);
    ///登录应答
    virtual void OnRspUserLogin(TORALEV1API::CTORATstpRspUserLoginField *pRspUserLoginField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID);
    ///登出应答
    virtual void OnRspUserLogout(TORALEV1API::CTORATstpUserLogoutField *pUserLogoutField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID);
    ///订阅行情应答
    virtual void OnRspSubMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///退订行情应答
    virtual void OnRspUnSubMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///订阅盘后行情应答
    virtual void OnRspSubPHMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///退订盘后行情应答
    virtual void OnRspUnSubPHMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///订阅特定行情应答
    virtual void OnRspSubSpecialMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///退订特定行情应答
    virtual void OnRspUnSubSpecialMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///订阅简易行情应答（仅TCP模式下可用）
    virtual void OnRspSubSimplifyMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///退订简易行情应答（仅TCP模式下可用）
    virtual void OnRspUnSubSimplifyMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///订阅合约状态应答
    virtual void OnRspSubSecurityStatus(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///退订合约状态应答
    virtual void OnRspUnSubSecurityStatus(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///订阅市场状态应答
    virtual void OnRspSubMarketStatus(TORALEV1API::CTORATstpSpecificMarketField *pSpecificMarketField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///退订市场状态应答
    virtual void OnRspUnSubMarketStatus(TORALEV1API::CTORATstpSpecificMarketField *pSpecificMarketField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///订阅国际市场互联状态应答
    virtual void OnRspSubImcParams(TORALEV1API::CTORATstpSpecificMarketField *pSpecificMarketField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///退订国际市场互联状态应答
    virtual void OnRspUnSubImcParams(TORALEV1API::CTORATstpSpecificMarketField *pSpecificMarketField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///查询行情快照应答（仅TCP模式下可用）
    virtual void OnRspInquiryMarketDataMirror(TORALEV1API::CTORATstpMarketDataField *pMarketDataField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID, bool bIsLast);
    ///查询盘后行情快照应答（仅TCP模式下可用）
    virtual void OnRspInquiryPHMarketDataMirror(TORALEV1API::CTORATstpPHMarketDataField *pPHMarketDataField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID, bool bIsLast);
    ///查询特定行情快照应答（仅TCP模式下可用）
    virtual void OnRspInquirySpecialMarketDataMirror(TORALEV1API::CTORATstpSpecialMarketDataField *pMarketDataField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField, int nRequestID, bool bIsLast);
    ///行情通知
    virtual void OnRtnMarketData(TORALEV1API::CTORATstpMarketDataField *pMarketDataField);
    ///盘后行情通知
    virtual void OnRtnPHMarketData(TORALEV1API::CTORATstpPHMarketDataField *pPHMarketDataField);
    ///特定行情通知
    virtual void OnRtnSpecialMarketData(TORALEV1API::CTORATstpSpecialMarketDataField *pSpecialMarketDataField);
    ///简易行情通知（仅TCP模式下可用）
    virtual void OnRtnSimplifyMarketData(TORALEV1API::CTORATstpSimplifyMarketDataField *pSimplifyMarketDataField);
    ///合约状态
    virtual void OnRtnSecurityStatus(TORALEV1API::CTORATstpSecurityStatusField *pSecurityStatusField);
    ///市场状态
    virtual void OnRtnMarketStatus(TORALEV1API::CTORATstpMarketStatusField *pMarketStatusField);
    ///订阅合成快照应答（衍生服务）
    virtual void OnRspSubRapidMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///退订合成快照应答（衍生服务）
    virtual void OnRspUnSubRapidMarketData(TORALEV1API::CTORATstpSpecificSecurityField *pSpecificSecurityField, TORALEV1API::CTORATstpRspInfoField *pRspInfoField);
    ///合成快照通知（衍生服务）
    virtual void OnRtnRapidMarketData(TORALEV1API::CTORATstpRapidMarketDataField *pRapidMarketDataField);
protected:


};

#endif // TORAL1MARKETGATEWAY_H
