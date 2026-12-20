std::vector<mango_studio::Pixel> readFlightStudio(IWICImagingFactory* wic,int resourceId) {
    using Microsoft::WRL::ComPtr;
    const auto module=reinterpret_cast<HMODULE>(&__ImageBase);
    const auto resource=FindResourceW(module,MAKEINTRESOURCEW(resourceId),MAKEINTRESOURCEW(10));
    if(!wic || !resource) return {};
    auto bytes=static_cast<BYTE*>(LockResource(LoadResource(module,resource)));
    DWORD count=SizeofResource(module,resource);
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> convert;
    if(!bytes || !count || FAILED(wic->CreateStream(&stream)) ||
       FAILED(stream->InitializeFromMemory(bytes,count)) ||
       FAILED(wic->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)) ||
       FAILED(decoder->GetFrame(0,&frame)) || FAILED(wic->CreateBitmapScaler(&scaler)) ||
       FAILED(scaler->Initialize(frame.Get(),mango_scene::W,mango_scene::H,WICBitmapInterpolationModeFant)) ||
       FAILED(wic->CreateFormatConverter(&convert)) ||
       FAILED(convert->Initialize(scaler.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,
                                  nullptr,0,WICBitmapPaletteTypeMedianCut))) return {};
    std::vector<mango_studio::Pixel> plate(mango_scene::N);
    if(FAILED(convert->CopyPixels(nullptr,mango_scene::W*4,mango_scene::N*4,
                                  reinterpret_cast<BYTE*>(plate.data())))) return {};
    return plate;
}

const std::vector<mango_studio::Pixel>& flightStudio(IWICImagingFactory* wic,bool wide) {
    if(wide) {
        static const auto large=readFlightStudio(wic,102);
        return large;
    }
    static const auto plate=readFlightStudio(wic,101);
    return plate;
}
