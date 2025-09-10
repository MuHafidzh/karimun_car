#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <stdint.h>

// BMS data structure
struct BMSData
{
    // Charger data (0x1806E5F4)
    float charger_voltage;
    float charger_current;
    uint8_t control_charger;

    // BMS Data 1 (0x02018100)
    float total_voltage;
    float current;
    uint16_t soc;
    float ah;

    // BMS Data 2 (0x02028100)
    uint16_t soh;
    uint16_t running_time;
    uint16_t cycle_times;

    // BMS Data 3 (0x02038100)
    uint16_t battery_pack_status;
    uint16_t battery_protect_info;

    // BMS Data 4 (0x02048100)
    uint16_t vmax;
    uint16_t vmin;
    uint8_t vmax_num;
    uint8_t vmin_num;

    // BMS Data 5 (0x02058100)
    float max_temp;
    float min_temp;

    // BMS Data 6 (0x02068100)
    float t1;
    float t2;
    float t3;

    // Cell voltages (32 cells)
    uint16_t cell[32];
};

BMSData bms_data = {0};

void parseChargerData(const struct can_frame &frame)
{
    if (frame.can_dlc != 8)
        return;

    // BIG ENDIAN (Motorola format)
    uint16_t voltage_raw = (frame.data[0] << 8) | frame.data[1];
    uint16_t current_raw = (frame.data[2] << 8) | frame.data[3];

    bms_data.charger_voltage = voltage_raw * 0.1f; // 0.1V/bit
    bms_data.charger_current = current_raw * 0.1f; // 0.1A/bit
    bms_data.control_charger = frame.data[4];

    printf("Charger Data:\n");
    printf("  Voltage: %.1f V\n", bms_data.charger_voltage);
    printf("  Current: %.1f A\n", bms_data.charger_current);
    printf("  Control: 0x%02X\n", bms_data.control_charger);
}

void parseBMSData1(const struct can_frame &frame)
{
    if (frame.can_dlc != 8)
        return;

    // BIG ENDIAN (Motorola format)
    uint16_t voltage_raw = (frame.data[0] << 8) | frame.data[1];
    uint16_t current_raw = (frame.data[2] << 8) | frame.data[3];
    uint16_t soc_raw = (frame.data[4] << 8) | frame.data[5];
    uint16_t ah_raw = (frame.data[6] << 8) | frame.data[7];

    bms_data.total_voltage = voltage_raw * 0.01f; // 0.01V/bit

    // FIXED: Current calculation with 1000A offset and 0.1A resolution
    // Example: 10200 = (10200 - 10000) * 0.1 = 20.0A
    bms_data.current = (current_raw - 10000) * 0.1f; // 0.1A/bit, offset -1000A

    bms_data.soc = soc_raw; // 1%/bit

    // FIXED: AH calculation with 0.01AH resolution
    // Example: 10000 = 10000 * 0.01 = 100.00AH
    bms_data.ah = ah_raw * 0.01f; // 0.01AH/bit

    printf("BMS Data 1:\n");
    printf("  Total Voltage: %.2f V\n", bms_data.total_voltage);
    printf("  Current: %.1f A\n", bms_data.current);
    printf("  SOC: %d %%\n", bms_data.soc);
    printf("  AH: %.2f AH\n", bms_data.ah);
}

void parseBMSData2(const struct can_frame &frame)
{
    if (frame.can_dlc != 8)
        return;

    // BIG ENDIAN (Motorola format)
    bms_data.soh = (frame.data[0] << 8) | frame.data[1];
    bms_data.running_time = (frame.data[2] << 8) | frame.data[3];
    bms_data.cycle_times = (frame.data[4] << 8) | frame.data[5];

    printf("BMS Data 2:\n");
    printf("  SOH: %d %%\n", bms_data.soh);
    printf("  Running Time: %d hours\n", bms_data.running_time);
    printf("  Cycle Times: %d\n", bms_data.cycle_times);
}

void parseBMSData3(const struct can_frame &frame)
{
    if (frame.can_dlc != 8)
        return;

    // BIG ENDIAN (Motorola format)
    bms_data.battery_pack_status = (frame.data[0] << 8) | frame.data[1];
    bms_data.battery_protect_info = (frame.data[2] << 8) | frame.data[3];

    printf("BMS Data 3:\n");
    printf("  Battery Pack Status: 0x%04X\n", bms_data.battery_pack_status);
    printf("  Battery Protect Info: 0x%04X\n", bms_data.battery_protect_info);
}

void parseBMSData4(const struct can_frame &frame)
{
    if (frame.can_dlc != 8)
        return;

    // BIG ENDIAN (Motorola format)
    bms_data.vmax = (frame.data[0] << 8) | frame.data[1];
    bms_data.vmin = (frame.data[2] << 8) | frame.data[3];
    bms_data.vmax_num = frame.data[4];
    bms_data.vmin_num = frame.data[5];

    printf("BMS Data 4:\n");
    printf("  Vmax: %d mV (Cell %d)\n", bms_data.vmax, bms_data.vmax_num);
    printf("  Vmin: %d mV (Cell %d)\n", bms_data.vmin, bms_data.vmin_num);
}

void parseBMSData5(const struct can_frame &frame)
{
    if (frame.can_dlc != 8)
        return;

    // BIG ENDIAN (Motorola format)
    uint16_t max_temp_raw = (frame.data[0] << 8) | frame.data[1];
    uint16_t min_temp_raw = (frame.data[2] << 8) | frame.data[3];

    bms_data.max_temp = (max_temp_raw * 0.1f) - 40.0f;
    bms_data.min_temp = (min_temp_raw * 0.1f) - 40.0f;

    printf("BMS Data 5:\n");
    printf("  Max Temp: %.1f °C\n", bms_data.max_temp);
    printf("  Min Temp: %.1f °C\n", bms_data.min_temp);
}

void parseBMSData6(const struct can_frame &frame)
{
    if (frame.can_dlc != 8)
        return;

    // BIG ENDIAN (Motorola format)
    uint16_t t1_raw = (frame.data[0] << 8) | frame.data[1];
    uint16_t t2_raw = (frame.data[2] << 8) | frame.data[3];
    uint16_t t3_raw = (frame.data[4] << 8) | frame.data[5];

    bms_data.t1 = (t1_raw * 0.1f) - 40.0f;
    bms_data.t2 = (t2_raw * 0.1f) - 40.0f;
    bms_data.t3 = (t3_raw * 0.1f) - 40.0f;

    printf("BMS Data 6:\n");
    printf("  T1: %.1f °C\n", bms_data.t1);
    printf("  T2: %.1f °C\n", bms_data.t2);
    printf("  T3: %.1f °C\n", bms_data.t3);
}

void parseCellVoltages(const struct can_frame &frame, int cell_offset)
{
    if (frame.can_dlc != 8)
        return;

    printf("Cell Voltages %d-%d:\n", cell_offset + 1, cell_offset + 4);

    for (int i = 0; i < 4; i++)
    {
        // BIG ENDIAN (Motorola format)
        bms_data.cell[cell_offset + i] = (frame.data[i * 2] << 8) | frame.data[i * 2 + 1];
        printf("  Cell %d: %d mV\n", cell_offset + i + 1, bms_data.cell[cell_offset + i]);
    }
}

void printBMSSummary()
{
    printf("\n=== BMS SUMMARY ===\n");
    printf("Pack Voltage: %.2f V\n", bms_data.total_voltage);
    printf("Pack Current: %.1f A\n", bms_data.current);
    printf("SOC: %d%%\n", bms_data.soc);
    printf("Cell Range: %d - %d mV\n", bms_data.vmin, bms_data.vmax);
    printf("Temp Range: %.1f - %.1f °C\n", bms_data.min_temp, bms_data.max_temp);
    printf("==================\n\n");
}

int main()
{
    int s;
    struct sockaddr_can addr;
    struct ifreq ifr;

    if ((s = socket(PF_CAN, SOCK_RAW, CAN_RAW)) < 0)
    {
        perror("Socket");
        return 1;
    }

    strcpy(ifr.ifr_name, "can0");
    ioctl(s, SIOCGIFINDEX, &ifr);

    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;
    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("Bind");
        return 1;
    }

    printf("BMS CAN Monitor Started...\n");
    printf("Press Ctrl+C to stop\n\n");

    int frame_count = 0;

    while (true)
    {
        struct can_frame frame;
        int nbytes = read(s, &frame, sizeof(struct can_frame));

        if (nbytes > 0)
        {
            frame_count++;

            // Parse based on CAN ID
            uint32_t can_id = frame.can_id & CAN_EFF_MASK;

            switch (can_id)
            {
            case 0x1806E5F4: // Charger Data
                parseChargerData(frame);
                break;

            case 0x02018100: // BMS Data 1
                parseBMSData1(frame);
                break;

            case 0x02028100: // BMS Data 2
                parseBMSData2(frame);
                break;

            case 0x02038100: // BMS Data 3
                parseBMSData3(frame);
                break;

            case 0x02048100: // BMS Data 4
                parseBMSData4(frame);
                break;

            case 0x02058100: // BMS Data 5
                parseBMSData5(frame);
                break;

            case 0x02068100: // BMS Data 6
                parseBMSData6(frame);
                break;

            // Cell voltage frames
            case 0x02108100: // Cells 1-4
                parseCellVoltages(frame, 0);
                break;

            case 0x02118100: // Cells 5-8
                parseCellVoltages(frame, 4);
                break;

            case 0x02128100: // Cells 9-12
                parseCellVoltages(frame, 8);
                break;

            case 0x02138100: // Cells 13-16
                parseCellVoltages(frame, 12);
                break;

            case 0x02148100: // Cells 17-20
                parseCellVoltages(frame, 16);
                break;

            case 0x02158100: // Cells 21-24
                parseCellVoltages(frame, 20);
                break;

            case 0x02168100: // Cells 25-28
                parseCellVoltages(frame, 24);
                break;

            case 0x02178100: // Cells 29-32
                parseCellVoltages(frame, 28);
                break;

            default:
                break;
            }

            // Print summary every 100 frames
            if (frame_count % 100 == 0)
            {
                printBMSSummary();
            }
        }
    }

    close(s);
    return 0;
}