import pandas as pd
import matplotlib.pyplot as plt

df = pd.read_csv('eps_log.csv', names=['timestamp', 'pwm', 'adc_value', 'norm'])
df['time_s'] = (df['timestamp'] - df['timestamp'].iloc[0]) / 1000.0

fig, axs = plt.subplots(3, 1, figsize=(10, 10), sharex=True)

axs[0].plot(df['time_s'], df['pwm'], color='b')
axs[0].set_ylabel('PWM')
axs[0].set_title('PWM vs Time')
axs[0].grid()

axs[1].plot(df['time_s'], df['adc_value'], color='g')
axs[1].set_ylabel('ADC Value')
axs[1].set_title('ADC Value vs Time')
axs[1].grid()

axs[2].plot(df['time_s'], df['norm'], color='r')
axs[2].set_ylabel('Normalized Value')
axs[2].set_title('Normalized Value vs Time')
axs[2].set_xlabel('Time (s)')
axs[2].grid()

plt.tight_layout()
plt.show()