import can
import csv
import time
import os

# Configuration flags
use_csv_eps = True
use_csv_ecu = True
use_csv_motor = True  # Fixed syntax error

motor_data_buffer = {
    'timestamp': None,
    'voltage_bus_v': '',
    'current_bus_a': '',
    'phase_current_a': '',
    'speed_rpm': '',
    'controller_temp_c': '',
    'motor_temp_c': '',
    'rpm_wheel': '',
    'kmh_motor': '',
    'kmh_wheel': ''
}

# Initialize CSV files with proper headers
def init_csv_files():
    # Create EPS log file
    if use_csv_eps:
        eps_exists = os.path.exists('eps_log.csv')
        eps_log = open('eps_log.csv', 'a', newline='')
        eps_writer = csv.writer(eps_log)
        if not eps_exists:
            eps_writer.writerow(['Timestamp', 'PWM', 'ADC Value', 'Normalized Value'])
    else:
        eps_log = None
        eps_writer = None

    # Create ECU log file
    if use_csv_ecu:
        ecu_exists = os.path.exists('ecu_log.csv')
        ecu_log = open('ecu_log.csv', 'a', newline='')
        ecu_writer = csv.writer(ecu_log)
        if not ecu_exists:
            ecu_writer.writerow(['Timestamp', 'Steinhart_Temp_C', 'Filtered_Pedal_ADC', 
                               'Current_Pedal_PWM', 'Throttle_MV'])
    else:
        ecu_log = None
        ecu_writer = None

    # Create Motor log file - SIMPLIFIED HEADERS
    if use_csv_motor:
        motor_exists = os.path.exists('motor_log.csv')
        motor_log = open('motor_log.csv', 'a', newline='')
        motor_writer = csv.writer(motor_log)
        if not motor_exists:
            motor_writer.writerow(['Timestamp', 'Voltage_Bus_V', 'Current_Bus_A', 
                                 'Phase_Current_A', 'RPM_Motor', 'RPM_Wheel','KMH_Motor','KMH_Wheel', 'Controller_Temp_C', 
                                 'Motor_Temp_C', ])
    else:
        motor_log = None
        motor_writer = None

    return eps_log, eps_writer, ecu_log, ecu_writer, motor_log, motor_writer

def get_timestamp_ms():
    return int(time.time() * 1000)

def to_signed16(val):
    return val - 0x10000 if val & 0x8000 else val

def parseECU(frame, csv_writer=None, csv_file=None):
    data = frame.data
    if len(data) != 8:
        print(f"Invalid DLC: {len(data)}")
        return

    steinhart_raw = to_signed16((data[1] << 8) | data[0])  # int16_t
    steinhart = steinhart_raw / 100.0

    filtered_pedal_adc_value = (data[3] << 8) | data[2]    # uint16_t

    current_pedal_pwm_ccr = (data[5] << 8) | data[4]       # uint16_t

    #1280, 2126,2973, 4238 this is throttle in mv after lc filter from pwm 29, 49, 69, and 99 that is 30% 50% 70% and 100% throttle
    # so the formula is 
    # Extract voltage bus from bytes 6-7 (from your STM32 code)
    voltage_bus_raw = (data[7] << 8) | data[6]  # uint16_t
    voltage_bus = voltage_bus_raw * 0.1  # Convert to volts
    
    throttle_mv = 50 + (4238 - 50) / 99 * current_pedal_pwm_ccr
    timestamp = get_timestamp_ms()

    print("ECU Frame:")
    print(f"  Steinhart Temperature: {steinhart:.2f}°C")
    print(f"  Filtered Pedal ADC Value: {filtered_pedal_adc_value}")
    print(f"  Current Pedal PWM CCR: {current_pedal_pwm_ccr}")
    print(f"  Throttle MV: {throttle_mv:.2f} mV")
    # print(f"  Voltage Bus: {voltage_bus}")

    # Log to ECU CSV
    if csv_writer and csv_file:
        csv_writer.writerow([timestamp, steinhart, filtered_pedal_adc_value, 
                           current_pedal_pwm_ccr, throttle_mv])
        csv_file.flush()
        
def write_motor_data_to_csv(csv_writer, csv_file):
    """Write the complete motor data row to CSV"""
    global motor_data_buffer
    
    if csv_writer and csv_file and motor_data_buffer['timestamp']:
        csv_writer.writerow([
            motor_data_buffer['timestamp'],
            motor_data_buffer['voltage_bus_v'],
            motor_data_buffer['current_bus_a'],
            motor_data_buffer['phase_current_a'],
            motor_data_buffer['speed_rpm'],
            motor_data_buffer['rpm_wheel'],
            motor_data_buffer['kmh_motor'],
            motor_data_buffer['kmh_wheel'],
            motor_data_buffer['controller_temp_c'],
            motor_data_buffer['motor_temp_c']
        ])
        csv_file.flush()
        
        # Reset buffer for next cycle
        for key in motor_data_buffer:
            if key != 'timestamp':
                motor_data_buffer[key] = ''

def parseEPS(frame, csv_writer=None, csv_file=None):
    data = frame.data
    if len(data) != 8:
        print(f"Invalid DLC: {len(data)}")
        return

    pwm = to_signed16((data[1] << 8) | data[0])        # int16_t
    adc_value = to_signed16((data[3] << 8) | data[2])  # int16_t
    norm = to_signed16((data[5] << 8) | data[4])       # int16_t

    timestamp = get_timestamp_ms()

    print("EPS Frame:")
    print(f"  PWM: {pwm}")
    print(f"  ADC Value: {adc_value}")
    print(f"  Normalized Value: {norm}")

    # Log to EPS CSV
    if csv_writer and csv_file:
        csv_writer.writerow([timestamp, pwm, adc_value, norm])
        csv_file.flush()
    
def parseMotorData1(frame, csv_writer=None, csv_file=None):
    """Parse Motor Data 1 (ID: 0x262) - BuffMotorMessage1"""
    if len(frame.data) != 8:
        print(f"Invalid DLC: {len(frame.data)}")
        return

    voltage_bus = (frame.data[0] | (frame.data[1] << 8))
    real_volt = voltage_bus * 0.1

    current_bus = (frame.data[2] | (frame.data[3] << 8)) - 32000
    real_current = current_bus * 0.1

    phase_current = (frame.data[4] | (frame.data[5] << 8)) - 32000
    real_phase_current = phase_current * 0.1

    speed = (frame.data[6] | (frame.data[7] << 8)) - 32000

    timestamp = get_timestamp_ms()

    print("Motor Data 1:")
    print(f"  Voltage Bus: {real_volt:.2f} V")
    print(f"  Current Bus: {real_current:.2f} A")
    print(f"  Phase Current: {real_phase_current:.2f} A")
    print(f"  Speed: {speed} RPM")

    motor_data_buffer['timestamp'] = timestamp
    motor_data_buffer['voltage_bus_v'] = real_volt
    motor_data_buffer['current_bus_a'] = real_current
    motor_data_buffer['phase_current_a'] = real_phase_current
    motor_data_buffer['speed_rpm'] = speed

def parseMotorData2(frame, csv_writer=None, csv_file=None):
    """Parse Motor Data 2 (ID: 0x263) - BuffMotorMessage2"""
    if len(frame.data) != 8:
        print(f"Invalid DLC: {len(frame.data)}")
        return

    # Parse according to your motor controller's protocol
    controller_temp = frame.data[0] - 40
    motor_temp = frame.data[1] - 40
    # status is data 2 and 3 error is 4,5,6
    
    status = (frame.data[2] | (frame.data[3] << 8))
    error = (frame.data[4] | (frame.data[5] << 8) | (frame.data[6] << 16))
    life_signal = frame.data[7]

    timestamp = get_timestamp_ms()

    print("Motor Data 2:")
    print(f"  Controller Temp: {controller_temp:.2f}°C")
    print(f"  Motor Temp: {motor_temp:.2f}°C")
    print(f"  Status: 0x{status:04X}")
    print(f"  Error: 0x{error:06X}")
    print(f"  Life Signal: 0x{life_signal:02X}")

    motor_data_buffer['controller_temp_c'] = controller_temp
    motor_data_buffer['motor_temp_c'] = motor_temp

def parseMotorData3(frame, csv_writer=None, csv_file=None):
    """Parse Motor Data 3 (ID: 0x264) - BuffMotorMessage3"""
    if len(frame.data) != 8:
        print(f"Invalid DLC: {len(frame.data)}")
        return

    kmh_motor = to_signed16((frame.data[1] << 8) | frame.data[0]) / 100.0
    rpm_wheel = to_signed16((frame.data[3] << 8) | frame.data[2]) / 100.0
    kmh_wheel = to_signed16((frame.data[5] << 8) | frame.data[4]) / 100.0

    timestamp = get_timestamp_ms()

    print("Motor Data 3:")
    print(f"  km/h Motor: {kmh_motor:.2f} km/h")
    print(f"  RPM Wheel: {rpm_wheel:.2f} RPM")
    print(f"  km/h Wheel: {kmh_wheel:.2f} km/h")

    motor_data_buffer['kmh_motor'] = kmh_motor
    motor_data_buffer['rpm_wheel'] = rpm_wheel
    motor_data_buffer['kmh_wheel'] = kmh_wheel
    
    write_motor_data_to_csv(csv_writer, csv_file)

def print_raw_frame(frame):
    """Print raw frame data for debugging"""
    data_hex = ' '.join([f'{b:02X}' for b in frame.data])
    print(f"Raw Frame ID: 0x{frame.arbitration_id:03X}, DLC: {len(frame.data)}, Data: {data_hex}")

def main():
    print("Starting Karimun CAN Monitor...")
    print("Press Ctrl+C to stop")
    
    # Initialize CSV files - now returns 6 variables
    eps_log, eps_writer, ecu_log, ecu_writer, motor_log, motor_writer = init_csv_files()
    
    try:
        # Initialize CAN bus
        bus = can.interface.Bus(channel='can0', interface='socketcan')
        print("CAN bus initialized successfully")
        
        frame_count = 0
        start_time = time.time()
        
        while True:
            frame = bus.recv(timeout=1.0)  # Add timeout to prevent blocking
            
            if frame is not None:
                frame_count += 1
                
                # Print frame counter every 100 frames (uncomment if needed)
                # if frame_count % 100 == 0:
                #     elapsed = time.time() - start_time
                #     print(f"\n--- Processed {frame_count} frames in {elapsed:.1f}s ---")
                
                frame_id = frame.arbitration_id & 0x7FF
                
                # Parse different frame types
                if frame_id == 0x260:  # EPS Data
                    parseEPS(frame, eps_writer, eps_log)
                elif frame_id == 0x261:  # ECU Data
                    parseECU(frame, ecu_writer, ecu_log)
                elif frame_id == 0x262:  # Motor Data 1
                    parseMotorData1(frame, motor_writer, motor_log)
                elif frame_id == 0x263:  # Motor Data 2
                    parseMotorData2(frame, motor_writer, motor_log)
                elif frame_id == 0x264:  # Motor Data 3
                    parseMotorData3(frame, motor_writer, motor_log)
                # else:
                #     # Print unknown frames for debugging (uncomment if needed)
                #     print(f"Unknown Frame ID: 0x{frame_id:03X}")
                #     print_raw_frame(frame)
                
                # print("-" * 50)
            # else:
            #     # No frame received within timeout
            #     print(".", end="", flush=True)
                
    except KeyboardInterrupt:
        print("\nStopping CAN monitor...")
        print(f"Total frames processed: {frame_count}")
    except Exception as e:
        print(f"Error: {e}")
    finally:
        # Close files properly
        if eps_log:
            eps_log.close()
            print("EPS log file closed")
        if ecu_log:
            ecu_log.close()
            print("ECU log file closed")
        if motor_log:
            motor_log.close()
            print("Motor log file closed")
        print("CAN monitor stopped")

if __name__ == "__main__":
    main()