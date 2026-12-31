#ifndef CAN_BIT_TIMING_H
#define CAN_BIT_TIMING_H

#include <cstdint>

class CanBitTiming
{
public:
    struct Result
    {
        uint32_t brp;
        uint32_t seg1;
        uint32_t seg2;
        uint32_t actualBaud;
        uint32_t actualSP;   // in Promille, z.B. 875 = 87,5 %
    };

    CanBitTiming(uint32_t fclk = 0, uint32_t arbitrationBaud = 0, uint32_t arbitrationSP = 0,
                 uint32_t dataBaud = 0, uint32_t dataSP = 0)
        : m_fclk(fclk), m_arbitrationBaud(arbitrationBaud), m_arbitrationSP(arbitrationSP),
          m_dataBaud(dataBaud), m_dataSP(dataSP) {}

    void set(uint32_t fclk, uint32_t arbitrationBaud, uint32_t arbitrationSP,
             uint32_t dataBaud, uint32_t dataSP)
    {
        m_fclk = fclk;
        m_arbitrationBaud = arbitrationBaud;
        m_arbitrationSP = arbitrationSP;
        m_dataBaud = dataBaud;
        m_dataSP = dataSP;
    }

    bool calculate(Result& arbitrationResult, Result& dataResult) const
    {
        if (m_arbitrationBaud == 0 || m_dataBaud == 0)
            return false;

        const uint32_t firstCommonBRP =
            (BRP_MIN[0] > BRP_MIN[1]) ? BRP_MIN[0] : BRP_MIN[1];
        const uint32_t lastCommonBRP =
            (BRP_MAX[0] < BRP_MAX[1]) ? BRP_MAX[0] : BRP_MAX[1];

        for (uint32_t brp = firstCommonBRP; brp <= lastCommonBRP; ++brp)
        {
            Result arbitrationCandidate;
            Result dataCandidate;
            if (calculateOne(brp, false, m_arbitrationBaud, m_arbitrationSP,
                             arbitrationCandidate) &&
                calculateOne(brp, true, m_dataBaud, m_dataSP, dataCandidate))
            {
                arbitrationResult = arbitrationCandidate;
                dataResult = dataCandidate;
                return true;
            }
        }

        bool arbitrationFound = false;
        for (uint32_t brp = BRP_MIN[0]; brp <= BRP_MAX[0]; ++brp)
        {
            if (calculateOne(brp, false, m_arbitrationBaud, m_arbitrationSP, arbitrationResult))
            {
                arbitrationFound = true;
                break;
            }
        }

        bool dataFound = false;
        for (uint32_t brp = BRP_MIN[1]; brp <= BRP_MAX[1]; ++brp)
        {
            if (calculateOne(brp, true, m_dataBaud, m_dataSP, dataResult))
            {
                dataFound = true;
                break;
            }
        }

        return arbitrationFound && dataFound;
    }

private:
    uint32_t m_fclk;
    uint32_t m_arbitrationBaud;
    uint32_t m_arbitrationSP;
    uint32_t m_dataBaud;
    uint32_t m_dataSP;

    bool calculateOne(uint32_t brp, bool canfd, uint32_t baud, uint32_t sp,
                      Result& result) const
    {
        const uint32_t mode = canfd ? 1 : 0;
        const uint64_t denominator = uint64_t(brp) * baud;
        const uint32_t ntq = (uint64_t(m_fclk) + denominator / 2) / denominator;
        if (ntq < 10)
            return false;

        bool found = false;
        uint32_t bestSPError = UINT32_MAX;

        for (uint32_t seg2 = SEG2_MIN[mode]; seg2 <= SEG2_MAX[mode]; ++seg2)
        {
            if (seg2 >= ntq - 1)
                continue;

            const uint32_t seg1 = ntq - 1 - seg2;
            if (seg1 < SEG1_MIN[mode] || seg1 > SEG1_MAX[mode])
                continue;

            const uint64_t divisor = uint64_t(brp) * ntq;
            const uint32_t actualBaud = m_fclk / divisor;
            const uint32_t actualSP = ((1 + seg1) * 1000 + ntq / 2) / ntq;
            const uint32_t spError = (actualSP > sp) ? actualSP - sp : sp - actualSP;

            if (!found || spError < bestSPError)
            {
                found = true;
                bestSPError = spError;
                result.brp = brp;
                result.seg1 = seg1;
                result.seg2 = seg2;
                result.actualBaud = actualBaud;
                result.actualSP = actualSP;
            }
        }
        return found;
    }

    /*
     * Diese Grenzen müssen ggf. an den
     * verwendeten CAN-Controller angepasst werden.
     */
    static constexpr uint32_t BRP_MIN[2]  = {  1,  1};
    static constexpr uint32_t BRP_MAX[2]  = {512, 32};
    static constexpr uint32_t SEG1_MIN[2] = {  1,  1};
    static constexpr uint32_t SEG1_MAX[2] = {256, 32};
    static constexpr uint32_t SEG2_MIN[2] = {  1,  1};
    static constexpr uint32_t SEG2_MAX[2] = {128, 16};
};

#endif // CAN_BIT_TIMING_H