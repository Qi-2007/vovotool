#pragma once

// Restore on normal and exceptional exits, unless the game changed the field.
template<class T> struct TemporaryField {
    P address;
    T saved,replacement;
    TemporaryField(P address,T saved,T replacement):address(address),saved(saved),replacement(replacement){
        write<T>(address,replacement);
    }
    TemporaryField(const TemporaryField&)=delete;
    TemporaryField& operator=(const TemporaryField&)=delete;
    ~TemporaryField(){
        if(read<T>(address,saved)==replacement)write<T>(address,saved);
    }
};
