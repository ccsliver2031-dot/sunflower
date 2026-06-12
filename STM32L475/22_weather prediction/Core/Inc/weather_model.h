#ifndef WEATHER_MODEL_H
#define WEATHER_MODEL_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
  float temp_c;
  float hum_pct;
  float surface_pressure_hpa;
  float light_w_m2;
} WeatherFeatures;

int WeatherModel_Predict(const WeatherFeatures *x);
const char *WeatherModel_Label(int weather_code);

#ifdef __cplusplus
}
#endif

#endif
