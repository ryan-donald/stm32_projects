This is a repo containing some basic firmware and drivers for my stm32 projects.

I have one project where I am communicating with my car's CAN bus through the OBD-II port using the Adafruit CAN Pal. The STM32 reads the reported speed from the car directly, and accurately. I tested this with my GNSS board and verified that the velocity reported by my GNSS board, which is calculated independently from the Doppler shift of the signals from the GNSS satellites. These two speeds were withing ~2% of eachother. 

I have ordered a custom shield pcb that connects to the header pins on the NUCLEO-N657X0-Q and supports the IMU and ToF sensor. I needed a way to rigidly connect the IMU and ToF sensors together for a few perception projects, and this was much cheaper as I already had the Nucleo board and breakout boards.

# Development Boards
- [NUCLEO-H723ZG](https://www.st.com/en/evaluation-tools/nucleo-h723zg.html)
- [NUCLEO-N657X0-Q](https://www.st.com/en/evaluation-tools/nucleo-n657x0-q.html)

# Sensors
- [ISM330 IMU](https://www.mouser.com/en/ProductDetail/STMicroelectronics/STEVAL-MKI207V1?qs=rkhjVJ6/3ELcl7BphSIWKQ%3D%3D&countryCode=US&currencyCode=USD)
- [SparkFun NEO-F10N L1/L5 GNSS](https://www.sparkfun.com/sparkfun-gnss-l1-l5-breakout-neo-f10n-sma.html)
- [VL53L9CX](https://www.digikey.com/en/products/detail/stmicroelectronics/STEVAL-VL53L9/29294599)
- [Adafruit CAN Pal](https://www.adafruit.com/product/5708) 

<div align="center">
  <img src="https://raw.githubusercontent.com/ryan-donald/stm32_projects/main/img/VL53L9.png" width="100%" alt="ToF sensor view">
</div>

<div align="center">
  <img src="https://raw.githubusercontent.com/ryan-donald/stm32_projects/main/img/VL53L9-3D.png" width="100%" alt="ToF sensor view">
</div>

<div align="center">
  <img src="https://raw.githubusercontent.com/ryan-donald/stm32_projects/main/img/stm_tof_imu_setup.jpeg" width="100%" alt="breadboard setup">
</div>

<div align="center">
  <img src="https://raw.githubusercontent.com/ryan-donald/stm32_projects/main/img/nucleo_shield.jpeg" width="100%" alt="nucleo shield pcb">
</div>