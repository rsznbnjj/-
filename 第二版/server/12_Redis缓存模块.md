# 12 Redis缂撳瓨妯″潡

## 妯″潡瀹氫綅

Redis 鐢ㄤ簬 session銆佸湪绾跨姸鎬併€侀檺娴併€侀獙璇佺爜銆佺儹鐐圭紦瀛樸€佹埧闂村垪琛ㄣ€佹帓琛屾鍜屽苟鍙戞帶鍒惰緟鍔╅敭銆?
## Key 璁捐

| Key | 绫诲瀷 | 杩囨湡 |
|---|---|---|
| `session:{sessionId}` | String | 7 澶?|
| `session_meta:{sessionId}` | Hash | 涓?session 鍚屾 |
| `user:{uid}:sessions` | Set | 涓?session 鍚屾 |
| `user:{uid}:online_sessions` | Set | 杩炴帴鏂紑娓呯悊 |
| `user:{uid}:info` | Hash | 5 鍒嗛挓 |
| `user:{uid}:items` | Set | 5 鍒嗛挓 |
| `online:count` | String | 鏃?|
| `room:list` | Hash | 鎴块棿鍏抽棴鍒犻櫎锛屼粎瀛樺叕寮€瀛楁涓?`has_password` |
| `room:list:version` | String | 鏃?|
| `room:list:subscribers` | Set | 杩炴帴鏂紑娓呯悊 |
| `room:lock:{roomId}` | String | 3 绉?|
| `rank:rating` | ZSet | 5 鍒嗛挓鍒锋柊 |
| `rank:rating:building` | ZSet | 鍒锋柊浠诲姟鏈熼棿涓存椂瀛樺湪 |
| `rank:streak` | ZSet | 5 鍒嗛挓鍒锋柊 |
| `rank:winrate` | ZSet | 5 鍒嗛挓鍒锋柊 |
| `verify:{email}` | String | 5 鍒嗛挓 |
| `reset_code:{email}` | String | 5 鍒嗛挓 |
| `email_limit:{email}` | String | 60 绉?|
| `email_limit:{ip}` | String | 60 绉?|
| `reg_limit:{ip}` | String | 60 绉?|
| `login_fail:ip:{ip}` | String | 5 鍒嗛挓 |
| `login_fail:username:{username}` | String | 5 鍒嗛挓 |
| `login_fail:pair:{username}:{ip}` | String | 5 鍒嗛挓 |
| `game:{roomId}:state` | Hash | 瀵瑰眬缁撴潫鍚庡垹闄?|

## 灏佽鎺ュ彛

| 鏂规硶 | 鐢ㄩ€?|
|---|---|
| `get/setEx/del` | 鏅€氱紦瀛?|
| `incr/expire` | 闄愭祦涓庢瘡鏃ラ噾甯佺疮璁?|
| `sadd/srem/smembers` | session 鍜屽湪绾块泦鍚?|
| `hset/hdel/hgetall` | 鎴块棿鍒楄〃鍜屽灞€鐑姸鎬?|
| `setnx` | 闅忔満鍖归厤鍒嗗竷寮忛攣 |
| `rename` | 鎺掕姒滃師瀛愬垏鎹?|
| `zadd/zrevrange` | 鎺掕姒?|

## 涓€鑷存€х瓥鐣?
- 鐢ㄦ埛淇℃伅鏇存柊锛氬厛鍐?MySQL锛屽啀鍒?Redis銆?- 鍟嗗煄閬撳叿鍒楄〃锛? 鍒嗛挓缂撳瓨銆?- 鐢ㄦ埛閬撳叿鍒楄〃锛氳喘涔板悗鍒犻櫎缂撳瓨銆?- 鎴块棿鍒楄〃锛氭湇鍔＄鍐呭瓨涓烘潈濞佺姸鎬侊紝Redis `room:list` 浣滀负澶у巺鎺ㄩ€佸拰鏂嚎鎭㈠鐑暟鎹紱姣忔鍙樻洿閫掑 `room:list:version`銆?- 鎺掕姒滐細鍏堝啓 `*:building` 涓存椂 Key锛屽啀閫氳繃 `RENAME` 鍘熷瓙鍒囨崲锛岀姝?`DEL rank:*` 鍚庨噸寤恒€?- 鎴块棿瀵嗙爜涓嶈繘鍏?Redis锛涘闇€灞曠ず锛屽彧鏆撮湶 `has_password` 鏍囪銆?- 鏂嚎閲嶈繛锛氬厑璁哥敤 `game:{roomId}:state` 瀛樻斁鏈€杩戞鐩樸€佸洖鍚堛€佽鏃跺揩鐓э紝浣?MySQL 钀藉簱浠嶆槸鏈€缁堟潈濞併€?
## 楠屾敹鏍囧噯

- Redis 缂撳瓨鍑荤┛鏃惰兘鍥炴簮 MySQL銆?- Redis 涓存椂涓嶅彲鐢ㄦ椂锛岀櫥褰曞拰瀵瑰眬鏍稿績娴佺▼搴旇繑鍥炴槑纭敊璇紝涓嶅穿婧冦€?- 杩炴帴鏂紑鍚庡湪绾块泦鍚堣兘娓呯悊銆?- 闅忔満鍔犲叆楂樺苟鍙戝満鏅笅锛屽垎甯冨紡閿佷笉浼氶€犳垚鎴块棿瓒呭憳銆?- 鎺掕姒滃埛鏂版湡闂村鎴风璇讳笉鍒扮┖姒溿€?


