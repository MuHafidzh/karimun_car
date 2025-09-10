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
#include <fstream>
#include <chrono>

// Tambahkan variabel global untuk file log
std::ofstream eps_log("eps_log.csv", std::ios::app);

// Fungsi untuk mendapatkan timestamp (ms sejak epoch)
uint64_t get_timestamp_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

void parseECU(const struct can_frame &frame) {
    if (frame.can_dlc != 8) {
        printf("Invalid DLC: %d\n", frame.can_dlc);
        return;
    }

    int16_t steinhart_raw = (frame.data[1] << 8) | frame.data[0];
    float steinhart = steinhart_raw / 100.0f;

    uint16_t filtered_pedal_adc_value = (frame.data[3] << 8) | frame.data[2];

    uint16_t current_pedal_pwm_ccr = (frame.data[5] << 8) | frame.data[4];

    printf("ECU Frame:\n");
    printf("  Steinhart: %.2f\n", steinhart);
    printf("  Filtered Pedal ADC Value: %u\n", filtered_pedal_adc_value);
    printf("  Current Pedal PWM CCR: %u\n", current_pedal_pwm_ccr);
}

void parseEPS(const struct can_frame &frame) {
    if (frame.can_dlc != 8) {
        printf("Invalid DLC: %d\n", frame.can_dlc);
        return;
    }

    int16_t pwm = (frame.data[1] << 8) | frame.data[0];
    int16_t adc_value = (frame.data[3] << 8) | frame.data[2];
    int16_t norm = (frame.data[5] << 8) | frame.data[4];

    uint64_t timestamp = get_timestamp_ms();

    printf("EPS Frame:\n");
    printf("  PWM: %d\n", pwm);
    printf("  ADC Value: %d\n", adc_value);
    printf("  Normalized Value: %d\n", norm);

    // Simpan ke CSV: timestamp, pwm, adc_value, norm
    if (eps_log.is_open()) {
        eps_log << timestamp << "," << pwm << "," << adc_value << "," << norm << "\n";
        eps_log.flush();
    }

}

		//    VoltageBus = (uint16_t)(RxData2[0] | RxData2[1] << 8);
		//    RealVolt = (float)VoltageBus*0.1;
		//    CurrentBus = (int16_t)(RxData2[2] | RxData2[3] << 8) - 32000;
		//    RealCurrent = (float)CurrentBus*0.1;
		//    PhaseCurrent = (int16_t)(RxData2[4] | RxData2[5] << 8) - 32000;
		//    RealPhaseCurrent = (float)PhaseCurrent*0.1;
		//    Speed = (int16_t)(RxData2[6] | RxData2[7] << 8) - 32000;
void parseMotorData(const struct can_frame &frame)
{
    if (frame.can_dlc != 8) {
        printf("Invalid DLC: %d\n", frame.can_dlc);
        return;
    }

    uint16_t voltage_bus = (frame.data[0] | (frame.data[1] << 8));
    float real_volt = voltage_bus * 0.1f;

    int16_t current_bus = (int16_t)(frame.data[2] | (frame.data[3] << 8)) - 32000;
    float real_current = current_bus * 0.1f;

    int16_t phase_current = (int16_t)(frame.data[4] | (frame.data[5] << 8)) - 32000;
    float real_phase_current = phase_current * 0.1f;

    int16_t speed = (int16_t)(frame.data[6] | (frame.data[7] << 8)) - 32000;

    printf("Motor Data:\n");
    printf("  Voltage Bus: %.2f V\n", real_volt);
    printf("  Current Bus: %.2f A\n", real_current);
    printf("  Phase Current: %.2f A\n", real_phase_current);
    printf("  Speed: %d RPM\n", speed);
}

int main() {
    int s;
    struct sockaddr_can addr;
    struct ifreq ifr;

    if ((s = socket(PF_CAN, SOCK_RAW, CAN_RAW)) < 0) {
        perror("Socket");
        return 1;
    }

    strcpy(ifr.ifr_name, "can0");
    ioctl(s, SIOCGIFINDEX, &ifr);

    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;
    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("Bind");
        return 1;
    }

while (true) {
    struct can_frame frame;
    int nbytes = read(s, &frame, sizeof(struct can_frame));
    if (nbytes > 0) {

        // if ((frame.can_id & CAN_SFF_MASK) == 0x260) {
        //     parseEPS(frame);
        // }
        if ((frame.can_id & CAN_SFF_MASK) == 0x261) {
            parseECU(frame);
        }

        else if ((frame.can_id & CAN_SFF_MASK) == 0x262) {
            parseMotorData(frame);
        }
    }
}

    close(s);
    if (eps_log.is_open()) eps_log.close();
    return 0;
}