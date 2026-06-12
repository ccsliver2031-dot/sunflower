#include "weather_model.h"

static int tree_0(const WeatherFeatures *x)
{
  if (x->hum_pct <= 99.825001f)
  {
    if (x->light_w_m2 <= 22909.915f)
    {
      if (x->surface_pressure_hpa <= 1010.41f)
      {
        if (x->temp_c <= 13.79f)
        {
          return 3;
        }
        else
        {
          return 3;
        }
      }
      else
      {
        if (x->hum_pct <= 89.010002f)
        {
          return 2;
        }
        else
        {
          return 0;
        }
      }
    }
    else
    {
      if (x->surface_pressure_hpa <= 1016.74f)
      {
        if (x->surface_pressure_hpa <= 1009.675f)
        {
          return 3;
        }
        else
        {
          return 1;
        }
      }
      else
      {
        if (x->temp_c <= 21.965f)
        {
          return 0;
        }
        else
        {
          return 1;
        }
      }
    }
  }
  else
  {
    if (x->temp_c <= 7.0050001f)
    {
      if (x->temp_c <= 6.6599998f)
      {
        return 3;
      }
      else
      {
        return 0;
      }
    }
    else
    {
      if (x->surface_pressure_hpa <= 1011.68f)
      {
        return 3;
      }
      else
      {
        if (x->temp_c <= 12.605f)
        {
          return 3;
        }
        else
        {
          return 3;
        }
      }
    }
  }
}
static int tree_1(const WeatherFeatures *x)
{
  if (x->hum_pct <= 99.795002f)
  {
    if (x->light_w_m2 <= 24723.34f)
    {
      if (x->temp_c <= 10.36f)
      {
        if (x->hum_pct <= 84.07f)
        {
          return 2;
        }
        else
        {
          return 0;
        }
      }
      else
      {
        if (x->light_w_m2 <= 46.224998f)
        {
          return 2;
        }
        else
        {
          return 2;
        }
      }
    }
    else
    {
      if (x->surface_pressure_hpa <= 1018.33f)
      {
        if (x->surface_pressure_hpa <= 1014.4f)
        {
          return 1;
        }
        else
        {
          return 1;
        }
      }
      else
      {
        if (x->temp_c <= 12.42f)
        {
          return 0;
        }
        else
        {
          return 0;
        }
      }
    }
  }
  else
  {
    if (x->surface_pressure_hpa <= 1011.68f)
    {
      if (x->temp_c <= 14.23f)
      {
        return 3;
      }
      else
      {
        if (x->surface_pressure_hpa <= 1006.17f)
        {
          return 3;
        }
        else
        {
          return 3;
        }
      }
    }
    else
    {
      if (x->surface_pressure_hpa <= 1012.185f)
      {
        if (x->temp_c <= 13.535f)
        {
          return 2;
        }
        else
        {
          return 2;
        }
      }
      else
      {
        if (x->temp_c <= 8.1450002f)
        {
          return 0;
        }
        else
        {
          return 3;
        }
      }
    }
  }
}
static int tree_2(const WeatherFeatures *x)
{
  if (x->hum_pct <= 99.785f)
  {
    if (x->hum_pct <= 78.720001f)
    {
      if (x->temp_c <= 16.025001f)
      {
        if (x->temp_c <= 12.92f)
        {
          return 2;
        }
        else
        {
          return 2;
        }
      }
      else
      {
        if (x->hum_pct <= 72.035f)
        {
          return 1;
        }
        else
        {
          return 3;
        }
      }
    }
    else
    {
      if (x->light_w_m2 <= 59.27f)
      {
        if (x->surface_pressure_hpa <= 1012.46f)
        {
          return 2;
        }
        else
        {
          return 0;
        }
      }
      else
      {
        if (x->surface_pressure_hpa <= 1015.405f)
        {
          return 3;
        }
        else
        {
          return 0;
        }
      }
    }
  }
  else
  {
    if (x->surface_pressure_hpa <= 1011.56f)
    {
      if (x->temp_c <= 14.24f)
      {
        return 3;
      }
      else
      {
        if (x->surface_pressure_hpa <= 1005.99f)
        {
          return 3;
        }
        else
        {
          return 3;
        }
      }
    }
    else
    {
      if (x->temp_c <= 12.635f)
      {
        if (x->temp_c <= 7.9750001f)
        {
          return 0;
        }
        else
        {
          return 3;
        }
      }
      else
      {
        if (x->temp_c <= 14.305f)
        {
          return 2;
        }
        else
        {
          return 3;
        }
      }
    }
  }
}
static int tree_3(const WeatherFeatures *x)
{
  if (x->hum_pct <= 99.064999f)
  {
    if (x->surface_pressure_hpa <= 1009.575f)
    {
      if (x->temp_c <= 14.0f)
      {
        return 3;
      }
      else
      {
        if (x->surface_pressure_hpa <= 1005.275f)
        {
          return 3;
        }
        else
        {
          return 2;
        }
      }
    }
    else
    {
      if (x->light_w_m2 <= 24053.194f)
      {
        if (x->surface_pressure_hpa <= 1017.445f)
        {
          return 0;
        }
        else
        {
          return 2;
        }
      }
      else
      {
        if (x->surface_pressure_hpa <= 1018.325f)
        {
          return 1;
        }
        else
        {
          return 0;
        }
      }
    }
  }
  else
  {
    if (x->hum_pct <= 99.849998f)
    {
      if (x->hum_pct <= 99.700001f)
      {
        if (x->temp_c <= 10.045f)
        {
          return 0;
        }
        else
        {
          return 3;
        }
      }
      else
      {
        if (x->light_w_m2 <= 10.21f)
        {
          return 0;
        }
        else
        {
          return 2;
        }
      }
    }
    else
    {
      if (x->surface_pressure_hpa <= 1011.68f)
      {
        return 3;
      }
      else
      {
        if (x->temp_c <= 12.525f)
        {
          return 3;
        }
        else
        {
          return 2;
        }
      }
    }
  }
}
static int tree_4(const WeatherFeatures *x)
{
  if (x->hum_pct <= 99.825001f)
  {
    if (x->hum_pct <= 69.215f)
    {
      if (x->temp_c <= 17.105f)
      {
        if (x->surface_pressure_hpa <= 1017.315f)
        {
          return 0;
        }
        else
        {
          return 2;
        }
      }
      else
      {
        if (x->light_w_m2 <= 65584.41f)
        {
          return 1;
        }
        else
        {
          return 0;
        }
      }
    }
    else
    {
      if (x->light_w_m2 <= 28750.235f)
      {
        if (x->surface_pressure_hpa <= 1011.76f)
        {
          return 3;
        }
        else
        {
          return 0;
        }
      }
      else
      {
        if (x->light_w_m2 <= 30136.055f)
        {
          return 0;
        }
        else
        {
          return 0;
        }
      }
    }
  }
  else
  {
    if (x->temp_c <= 7.5899999f)
    {
      if (x->surface_pressure_hpa <= 1017.315f)
      {
        return 0;
      }
      else
      {
        return 2;
      }
    }
    else
    {
      if (x->surface_pressure_hpa <= 1011.68f)
      {
        if (x->temp_c <= 14.41f)
        {
          return 3;
        }
        else
        {
          return 3;
        }
      }
      else
      {
        if (x->surface_pressure_hpa <= 1012.185f)
        {
          return 2;
        }
        else
        {
          return 3;
        }
      }
    }
  }
}
static int tree_5(const WeatherFeatures *x)
{
  if (x->surface_pressure_hpa <= 1010.125f)
  {
    if (x->hum_pct <= 61.1f)
    {
      if (x->temp_c <= 22.05f)
      {
        if (x->light_w_m2 <= 29352.616f)
        {
          return 2;
        }
        else
        {
          return 1;
        }
      }
      else
      {
        if (x->hum_pct <= 48.164999f)
        {
          return 2;
        }
        else
        {
          return 3;
        }
      }
    }
    else
    {
      if (x->hum_pct <= 99.344997f)
      {
        if (x->temp_c <= 13.835f)
        {
          return 3;
        }
        else
        {
          return 3;
        }
      }
      else
      {
        if (x->hum_pct <= 99.830002f)
        {
          return 3;
        }
        else
        {
          return 3;
        }
      }
    }
  }
  else
  {
    if (x->hum_pct <= 83.334999f)
    {
      if (x->light_w_m2 <= 24701.16f)
      {
        if (x->temp_c <= 17.415f)
        {
          return 2;
        }
        else
        {
          return 1;
        }
      }
      else
      {
        if (x->surface_pressure_hpa <= 1018.33f)
        {
          return 1;
        }
        else
        {
          return 0;
        }
      }
    }
    else
    {
      if (x->surface_pressure_hpa <= 1012.455f)
      {
        if (x->hum_pct <= 91.545002f)
        {
          return 2;
        }
        else
        {
          return 3;
        }
      }
      else
      {
        if (x->hum_pct <= 99.904999f)
        {
          return 0;
        }
        else
        {
          return 3;
        }
      }
    }
  }
}
static int tree_6(const WeatherFeatures *x)
{
  if (x->surface_pressure_hpa <= 1010.07f)
  {
    if (x->light_w_m2 <= 28156.436f)
    {
      if (x->surface_pressure_hpa <= 1006.09f)
      {
        if (x->surface_pressure_hpa <= 1005.415f)
        {
          return 3;
        }
        else
        {
          return 3;
        }
      }
      else
      {
        if (x->hum_pct <= 99.84f)
        {
          return 2;
        }
        else
        {
          return 3;
        }
      }
    }
    else
    {
      if (x->temp_c <= 20.264999f)
      {
        return 1;
      }
      else
      {
        return 2;
      }
    }
  }
  else
  {
    if (x->light_w_m2 <= 22868.74f)
    {
      if (x->temp_c <= 12.5f)
      {
        if (x->temp_c <= 9.1200004f)
        {
          return 0;
        }
        else
        {
          return 3;
        }
      }
      else
      {
        if (x->surface_pressure_hpa <= 1016.65f)
        {
          return 2;
        }
        else
        {
          return 2;
        }
      }
    }
    else
    {
      if (x->light_w_m2 <= 78339.914f)
      {
        if (x->hum_pct <= 69.015003f)
        {
          return 1;
        }
        else
        {
          return 0;
        }
      }
      else
      {
        if (x->temp_c <= 23.85f)
        {
          return 0;
        }
        else
        {
          return 0;
        }
      }
    }
  }
}

int WeatherModel_Predict(const WeatherFeatures *x)
{
  unsigned char votes[128] = {0};
  int best_code = 0;
  unsigned char best_votes = 0;

  votes[tree_0(x)]++;
  votes[tree_1(x)]++;
  votes[tree_2(x)]++;
  votes[tree_3(x)]++;
  votes[tree_4(x)]++;
  votes[tree_5(x)]++;
  votes[tree_6(x)]++;

  if (votes[0] > best_votes) { best_votes = votes[0]; best_code = 0; }
  if (votes[1] > best_votes) { best_votes = votes[1]; best_code = 1; }
  if (votes[2] > best_votes) { best_votes = votes[2]; best_code = 2; }
  if (votes[3] > best_votes) { best_votes = votes[3]; best_code = 3; }
  return best_code;
}

const char *WeatherModel_Label(int weather_code)
{
  switch (weather_code)
  {
    case 0: return "clear";
    case 1: return "partly_cloudy";
    case 2: return "overcast";
    case 3: return "rain";
    default: return "unknown";
  }
}
