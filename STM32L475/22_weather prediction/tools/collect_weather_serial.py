import openmeteo_requests
import pandas as pd
import requests_cache
from retry_requests import retry

# 1. 设置缓存和重试
cache_session = requests_cache.CachedSession('.cache', expire_after = -1)
retry_session = retry(cache_session, retries = 5, backoff_factor = 0.2)
openmeteo = openmeteo_requests.Client(session = retry_session)

# 2. 配置参数
url = "https://archive-api.open-meteo.com/v1/archive"
params = {
	"latitude": 32.6364,
	"longitude": 120.0845,
	"start_date": "2026-04-19",
	"end_date": "2026-05-03",
	"hourly": ["temperature_2m", "relative_humidity_2m", "surface_pressure", "shortwave_radiation", "weather_code"],
}
responses = openmeteo.weather_api(url, params = params)
response = responses[0]

# 3. 解析每小时数据
hourly = response.Hourly()
hourly_data = {
    "date": pd.date_range(
        start = pd.to_datetime(hourly.Time(), unit = "s", utc = True),
        end =  pd.to_datetime(hourly.TimeEnd(), unit = "s", utc = True),
        freq = pd.Timedelta(seconds = hourly.Interval()),
        inclusive = "left"
    ),
    "temperature_2m": hourly.Variables(0).ValuesAsNumpy(),
    "relative_humidity_2m": hourly.Variables(1).ValuesAsNumpy(),
    "surface_pressure": hourly.Variables(2).ValuesAsNumpy(),
    "shortwave_radiation": hourly.Variables(3).ValuesAsNumpy(),
    "weather_code": hourly.Variables(4).ValuesAsNumpy(),
}

# 4. 转换为 DataFrame
hourly_dataframe = pd.DataFrame(data = hourly_data)

# 5. 【优化】为了 Excel 更好看，把时区信息去掉（Excel 不太喜欢带时区的时间）
hourly_dataframe['date'] = hourly_dataframe['date'].dt.tz_localize(None)

# 6. 【新增】导出到 Excel
file_name = "weather_history.xlsx"
hourly_dataframe.to_excel(file_name, index=False)

print(f"成功！数据已保存至: {file_name}")
