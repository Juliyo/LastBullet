#pragma once
#include "sim/world.hpp"
#include <cmath>
#include <string>
#include <utility>

namespace lb::client
{
// Resolve the equipment wheel once per simulation tick. Edges survive a
// render frame without a tick, but never leak into a later weapon shot.
struct EquipmentControls
{
    Gear selected = Gear::Weapon;
    int number = 0, wheel = 0;
    bool specialize = false, secondary = false, grab = false, ping = false, cancel = false;
    bool consumeFire = false, consumeAim = false;
    std::string warning;

    static float cooldown(const Fighter &me,Gear gear)
    {
        switch(gear)
        {
        case Gear::Gadget: return me.gadget;
        case Gear::Grenade: return me.grenade;
        case Gear::Scanner: return me.scanner;
        case Gear::Beam: {
            auto &b=spec(me.build);
            float cost=me.build==Build::Medium ? kit::beamStart : b.cost;
            return std::max(0.f,(cost-me.energy)/b.recharge);
        }
        default: return 0;
        }
    }

    void apply(Command &c,const Fighter &me,bool clicked)
    {
        bool trigger=c.fire;
        if(!trigger) consumeFire=false;
        if(!c.aim) consumeAim=false;
        c.ping=std::exchange(ping,false);
        c.grab=std::exchange(grab,false);
        const bool q=std::exchange(specialize,false);
        const int key=std::exchange(number,0),turn=std::exchange(wheel,0);
        const bool swap=std::exchange(secondary,false),back=std::exchange(cancel,false);
        warning.clear();
        bool select=key||turn||q||swap;
        auto available=[&](Gear gear){
            if(me.loaded || me.holding>=0) warning="Lanza la carga con clic izquierdo";
            else if(me.motor.zip>=0) warning="Salta de la tirolina con Espacio";
            else if(c.use || me.task!=Task::None) warning="Suelta E para usar el equipo";
            else if(me.motor.dashTime>0 && gear!=Gear::Beam) warning="Espera a terminar el impulso";
            else if(float wait=cooldown(me,gear);wait>.001f)
                warning="Recargando   "+std::to_string(int(std::ceil(wait)))+" s";
            return warning.empty();
        };
        bool armed=selected!=Gear::Weapon;
        if(back && armed)
        {
            selected=Gear::Weapon;
            consumeAim=true;
            consumeFire=trigger;
        }
        else if(c.use || c.grab || me.loaded || me.holding>=0)
        {
            if(select && key!=1) available(Gear::Weapon);
            selected=Gear::Weapon;
            consumeFire|=armed && trigger;
        }
        else if(q)
        {
            if(me.build==Build::Medium)
            {
                if(selected==Gear::Beam) selected=Gear::Weapon;
                else if(available(Gear::Beam)) selected=Gear::Beam;
            }
            else if(available(Gear::Beam)) c.ability=true;
        }
        else if(swap||key==1)
        {
            selected=Gear::Weapon;
            if(swap)
            {
                // Atraco carries one gun a life: the arsenal has no other to
                // select, so X books the other one for the next life.
                c.arm=int8_t(1-me.arm);
            }
        }
        else if((key>=2 && key<=3) || turn)
        {
            // Weapon, gadget and grenade: the scanner is gone.
            int n=key;
            if(turn)
            {
                int i=selected==Gear::Weapon || selected==Gear::Beam ? 0 : int(selected)-1;
                n=1+(i+turn+3)%3;
            }
            Gear requested=n==1 ? Gear::Weapon : Gear(n);
            if(requested==Gear::Weapon || requested==selected) selected=Gear::Weapon;
            else if(available(requested) || cooldown(me,requested)>0) selected=requested;
        }
        if((armed && selected==Gear::Weapon && trigger) || (!warning.empty() && trigger)) consumeFire=true;
        if(consumeFire) c.fire=false;
        if(consumeAim) c.aim=false;
        c.gear=selected;
        if(selected==Gear::Weapon) return;

        c.aim=c.fire=c.reload=false;
        if(selected==Gear::Beam)
        {
            c.ability=trigger && !consumeFire;
        }
        else if(clicked && !consumeFire && available(selected))
        {
            c.gadget=selected==Gear::Gadget;
            c.grenade=selected==Gear::Grenade;

            selected=Gear::Weapon;
            consumeFire=true;
        }
    }
};
} // namespace lb::client
