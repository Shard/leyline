// Every holiday that a rule gives a day, as AzerothCore reckons it: `holiday year-month-day`.
#include "HolidayDateCalculator.h"
#include <cstdio>
int main(){ for(int y=2001;y<=2030;y++) for(auto const&r:HolidayDateCalculator::GetHolidayRules()){
 if(r.type==HolidayCalculationType::DARKMOON_FAIRE){ for(auto p:HolidayDateCalculator::GetDarkmoonFaireDates(r.month,y,1,r.offset)){auto d=HolidayDateCalculator::UnpackDate(p);printf("%d %d-%d-%d\n",r.holidayId,d.tm_year+1900,d.tm_mon+1,d.tm_mday);} continue;}
 auto d=HolidayDateCalculator::CalculateHolidayDate(r,y); printf("%d %d-%d-%d\n",r.holidayId,d.tm_year+1900,d.tm_mon+1,d.tm_mday);} }
